// logprocessorsi3k.cpp
#include "logprocessor.h"

QVector<Data::LogPoint> LogProcessor::decompressLogs(const QVector<Data::LogPoint>& compressed, int measureInterval)
{
    QVector<Data::LogPoint> decompressed;
    qint64 currentTime = compressed.first().timestamp;

    auto prev = compressed.first();
    auto point = compressed.first();
    int timeDelta = 0;
    for(int i = 1; i < compressed.size(); i++) {
        point = compressed.at(i);
        prev = compressed.at(i - 1);
        if(!point.interpolated) {
            int count = (point.amount == 0) ? 1 : point.amount;
            for (int i = 0; i < count; ++i) {
                auto p = point;
                p.timestamp = currentTime;
                p.amount = 1;
                decompressed.append(p);
                timeDelta = (point.timestamp - prev.timestamp);
                currentTime += timeDelta;
            }
        } else {
            // Тип 1: линейная интерполяция
            if (point.amount > 0) {
                float step = (point.tempCIn - prev.tempCIn) / point.amount;
                for (int i = 1; i < point.amount; ++i) {
                    auto p = point;
                    p.tempCIn = prev.tempCIn + step * i;
                    p.timestamp = currentTime;
                    p.amount = 1;
                    decompressed.append(p);
                    currentTime += timeDelta;
                }
            }
            // Финальная точка
            auto final = point;
            final.timestamp = currentTime;
            final.amount = 1;
            decompressed.append(final);
            currentTime += timeDelta;
        }
        prev = point;

        }

    return decompressed;
}

void LogProcessor::scoreRecords(QVector<Data::LogPoint>& data, float minTemp, float maxTemp, float minHumidity, float maxHumidity) {
    for(auto& point : data) {
        point.tempCIn > maxTemp ? point.tooHot = true : point.tooHot = false;
        point.tempCIn < minTemp ? point.tooCold = true : point.tooCold = false;
        if(minHumidity != maxHumidity) {
            point.humidityIn > maxHumidity ? point.tooHumid = true : point.tooHumid = false;
            point.humidityIn < minHumidity ? point.tooDry = true : point.tooDry = false;
        }
    }
}


// keeps the amount of displayed on-screen points to a fixed sample size to eliminate lag
void LogProcessor::decimateToSize(QVector<Data::LogPoint>& data, float targetSize)
{
    if (data.size() <= targetSize) return;

    int decimationRate = qRound(static_cast<double>(data.size()) / targetSize);
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0 && !data.at(i).isInspectionPoint)
            data.remove(i);
    }
}

int LogProcessor::scoreInspectionPoints(QVector<Data::LogPoint>& data, QVector<Data::Inspection> inspectionDates) const {
    int count = 0;
    for(int i = 0; i < data.size(); i++) {
        for(int k = 0; k < inspectionDates.size(); k++) {
            if(data.at(i).timestamp == inspectionDates.at(k).timeStart) {
                data[i].isInspectionPoint = true;
            }
        }
    }
    return 0;
}

float LogProcessor::calculateMinTemperature(const QVector<Data::LogPoint>& data, bool external) const {
    float minTemp = external ? data.first().tempCOut : data.first().tempCIn;
    for(auto& point : data) {
        float value = external ? point.tempCOut : point.tempCIn;
        if(value < minTemp)
            minTemp = value;
    }
    return minTemp;
}

float LogProcessor::calculateMaxTemperature(const QVector<Data::LogPoint>& data, bool external) const {
    float maxTemp = external ? data.first().tempCOut : data.first().tempCIn;
    for(auto& point : data) {
        float value = external ? point.tempCOut : point.tempCIn;
        if(value > maxTemp)
            maxTemp = value;
    }
    return maxTemp;
}

float LogProcessor::calculateAverageTemperature(const QVector<Data::LogPoint>& data, bool external) const {
    float average = 0;
    double sum = 0;
    // Проверка внутри цикла:
    for(auto& point : data) {
        float value = external ? point.tempCOut : point.tempCIn;
        if (qIsNaN(value) || qIsInf(value)) {
            qDebug() << "Invalid temperature value at index:" << &point - &data[0];
            continue;
        }
        sum += value;
    }
    average = sum / data.size();
    return average;
}

float LogProcessor::calculateWeightedAverageTemperature(const QVector<Data::LogPoint>& data, bool external) const {
    double weight = 0;
    double counter = 0;
    double result = 0;
    for(auto& point : data) {
        float value = external ? point.tempCOut : point.tempCIn;
        if (qIsNaN(value) || qIsInf(value)) {
            qDebug() << "Invalid temperature value at index:" << &point - &data[0];
            continue;
        }
        weight = point.amount * value;
        counter += point.amount;
        result += weight;
    }
    return result / counter;

}

float LogProcessor::calculateMinHumidity(const QVector<Data::LogPoint>& data, bool external) const {
    float min = external ? data.first().humidityOut : data.first().humidityIn;
    for(auto& point : data) {
        float value = external ? point.humidityOut : point.humidityIn;
        if(value < min)
            min = value;
    }
    return min;
}

float LogProcessor::calculateMaxHumidity(const QVector<Data::LogPoint>& data, bool external) const {
    float max = external ? data.first().humidityOut : data.first().humidityIn;
    for(auto& point : data) {
        float value = external ? point.humidityOut : point.humidityIn;
        if(value > max)
            max = value;
    }
    return max;
}

float LogProcessor::calculateAverageHumidity(const QVector<Data::LogPoint>& data, bool external) const {
    float average = 0;
    float sum = 0;
    for(auto& point : data)
        sum += external ? point.humidityOut : point.humidityIn;
    average = sum / data.size();
    return average;
}

float LogProcessor::calculateWeightedAverageHumidity(const QVector<Data::LogPoint>& data, bool external) const {
    float weight = 0;
    float counter = 0;
    float result = 0;
    for(auto& point : data) {
        float value = external ? point.humidityOut : point.humidityIn;
        weight = point.amount * value;
        counter += point.amount;
        result += weight;
    }
    return result / counter;

}


int LogProcessor::calculateIntervalViolationTime(const QVector<TableIntervals::RangeTableEntry>& data, double min, double max, int timeStep) const {
    int minutes = 0;
    for(auto& point : data) {
        if(point.temperature > max || point.temperature < min)
            minutes += timeStep;
    }
    return minutes;
}

qint64 LogProcessor::calculateViolationTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    qint64 time = 0;
    time = calculateOverheatTime(data, timeStep)
           + calculateOvercoolTime(data, timeStep)
           + calculateUnderHumidTime(data, timeStep)
           + calculateOverHumidTime(data, timeStep);
    return time;
}

qint64 LogProcessor::calculateNormTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    qint64 time = 0;
    for(auto& point : data) {
        if(!point.tooHot && !point.tooCold)
            time += timeStep;
    }
    return time;
}

qint64 LogProcessor::calculateOverheatTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    qint64 time = 0;
    for(auto& point : data)
        if(point.tooHot)
            time += timeStep;
    return time;
}

qint64 LogProcessor::calculateOvercoolTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    qint64 time = 0;
    for(auto& point : data)
        if(point.tooCold)
            time += timeStep;
    return time;
}


qint64 LogProcessor::calculateUnderHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    qint64 time = 0;
    for(auto& point : data)
        if(point.tooHumid)
            time += timeStep;
    return time;
}

qint64 LogProcessor::calculateOverHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    qint64 time = 0;
    for(auto& point : data)
        if(point.tooDry)
            time += timeStep;
    return time;
}