// logprocessorsi3k.cpp
#include "logprocessor.h"

QVector<Data::LogPoint> LogProcessor::decompressLogs(const QVector<Data::LogPoint>& compressed, int measureInterval)
{
    QVector<Data::LogPoint> decompressed;
    qint64 currentTime = compressed.first().timestamp;
    float prevTemp = compressed.first().tempCIn;

    for (const auto& point : compressed) {
        if (!point.interpolated) {
            // Тип 0: повторяющиеся значения
            int count = (point.amount == 0) ? 1 : point.amount;
            for (int i = 0; i < count; ++i) {
                Data::LogPoint p = point;
                p.timestamp = currentTime;
                p.amount = 1;
                decompressed.append(p);
                currentTime += measureInterval * 60;
            }
        } else {
            // Тип 1: линейная интерполяция
            if (point.amount > 0) {
                float step = (point.tempCIn - prevTemp) / point.amount;
                for (int i = 1; i < point.amount; ++i) {
                    Data::LogPoint p = point;
                    p.tempCIn = prevTemp + step * i;
                    p.timestamp = currentTime;
                    p.amount = 1;
                    decompressed.append(p);
                    currentTime += measureInterval * 60;
                }
            }
            // Финальная точка
            Data::LogPoint final = point;
            final.timestamp = currentTime;
            final.amount = 1;
            decompressed.append(final);
            currentTime += measureInterval * 60;
        }
        prevTemp = point.tempCIn;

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

bool LogProcessor::setInspectionPoint(QVector<Data::LogPoint>& data, QDate inspectionDate) {
    for(auto& point : data) {
        QDateTime pointTime = QDateTime::fromSecsSinceEpoch(point.timestamp);
        if(pointTime.date() >= inspectionDate
            && pointTime.date() <= inspectionDate.addDays(1)) {
                point.isInspectionPoint = true;
                return true;
        }
    }
    return false;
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

float LogProcessor::calculateMinTemperature(const QVector<Data::LogPoint>& data) const {
    float minTemp = data.first().tempCIn;
    for(auto& point : data) {
        if(point.tempCIn < minTemp)
            minTemp = point.tempCIn;
    }
    return minTemp;
}

float LogProcessor::calculateMaxTemperature(const QVector<Data::LogPoint>& data) const {
    float maxTemp = data.first().tempCIn;
    for(auto& point : data)
        if(point.tempCIn > maxTemp)
            maxTemp = point.tempCIn;
    return maxTemp;
}

float LogProcessor::calculateAverageTemperature(const QVector<Data::LogPoint>& data) const {
    float average = 0;
    double sum = 0;
    // Проверка внутри цикла:
    for(auto& point : data) {
        if (qIsNaN(point.tempCIn) || qIsInf(point.tempCIn)) {
            qDebug() << "Invalid temperature value at index:" << &point - &data[0];
            continue;
        }
        sum += point.tempCIn;
    }
    average = sum / data.size();
    return average;
}

float LogProcessor::calculateWeightedAverageTemperature(const QVector<Data::LogPoint>& data) const {
    double weight = 0;
    double counter = 0;
    double result = 0;
    for(auto& point : data) {
        if (qIsNaN(point.tempCIn) || qIsInf(point.tempCIn)) {
            qDebug() << "Invalid temperature value at index:" << &point - &data[0];
            continue;
        }
        weight = point.amount * point.tempCIn;
        counter += point.amount;
        result += weight;
    }
    return result / counter;

}

float LogProcessor::calculateMinHumidity(const QVector<Data::LogPoint>& data) const {
    float min = data.first().humidityIn;
    for(auto& point : data) {
        if(point.humidityIn < min)
            min = point.humidityIn;
    }
    return min;
}

float LogProcessor::calculateMaxHumidity(const QVector<Data::LogPoint>& data) const {
    float max = data.first().humidityIn;
    for(auto& point : data) {
        if(point.humidityIn > max)
            max = point.humidityIn;
    }
    return max;
}

float LogProcessor::calculateAverageHumidity(const QVector<Data::LogPoint>& data) const {
    float average = 0;
    float sum = 0;
    for(auto& point : data)
        sum += point.humidityIn;
    average = sum / data.size();
    return average;
}

float LogProcessor::calculateWeightedAverageHumidity(const QVector<Data::LogPoint>& data) const {
    float weight = 0;
    float counter = 0;
    float result = 0;
    for(auto& point : data) {
        weight = point.amount * point.humidityIn;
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

long LogProcessor::calculateViolationTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    time = calculateOverheatTime(data, timeStep)
           + calculateOvercoolTime(data, timeStep)
           + calculateUnderHumidTime(data, timeStep)
           + calculateOverHumidTime(data, timeStep);
    return time;
}

long LogProcessor::calculateNormTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data) {
        if(!point.tooHot && !point.tooCold)
            time += timeStep;
    }
    return time;
}

long LogProcessor::calculateOverheatTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooHot)
            time += timeStep;
    return time;
}

long LogProcessor::calculateOvercoolTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooCold)
            time += timeStep;
    return time;
}


long LogProcessor::calculateUnderHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooHumid)
            time += timeStep;
    return time;
}

long LogProcessor::calculateOverHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooDry)
            time += timeStep;
    return time;
}