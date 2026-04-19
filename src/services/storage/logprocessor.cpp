// logprocessorsi3k.cpp
#include "logprocessor.h"

QVector<Data::LogPoint> LogProcessor::decompressLogs(const QVector<Data::LogPoint>& compressed, int measureInterval)
{
    QVector<Data::LogPoint> decompressed;
    qint64 currentTime = compressed.first().timestamp;
    float prevTemp = compressed.first().tempC;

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
                float step = (point.tempC - prevTemp) / point.amount;
                for (int i = 1; i < point.amount; ++i) {
                    Data::LogPoint p = point;
                    p.tempC = prevTemp + step * i;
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
        prevTemp = point.tempC;

    }
    // filterAnomalies(decompressed);
    return decompressed;
}

void LogProcessor::scoreRecords(QVector<Data::LogPoint>& data, float minTemp, float maxTemp) {
    for(auto& point : data) {
        point.tempC > maxTemp ? point.tooHot = true : point.tooHot = false;
        point.tempC < minTemp ? point.tooCold = true : point.tooCold = false;
    }
}

void LogProcessor::decimateToSize(QVector<Data::LogPoint>& data, float targetSize)
{
    if (data.size() <= targetSize) return;

    int decimationRate = qRound(static_cast<double>(data.size()) / targetSize);
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
}

float LogProcessor::calculateMinTemperature(const QVector<Data::LogPoint>& data) const {
    float minTemp = data.first().tempC;
    for(auto& point : data) {
        if(point.tempC < minTemp)
            minTemp = point.tempC;
    }
    return minTemp;
}

float LogProcessor::calculateMaxTemperature(const QVector<Data::LogPoint>& data) const {
    float maxTemp = data.first().tempC;
    for(auto& point : data)
        if(point.tempC > maxTemp)
            maxTemp = point.tempC;
    return maxTemp;
}

float LogProcessor::calculateAverageTemperature(const QVector<Data::LogPoint>& data) const {
    float average = 0;
    float sum = 0;
    for(auto& point : data)
        sum += point.tempC;
    average = sum / data.size();
    return average;
}

float LogProcessor::calculateWeightedAverageTemperature(const QVector<Data::LogPoint>& data) const {
    float weight = 0;
    float counter = 0;
    float result = 0;
    for(auto& point : data) {
        weight = point.amount * point.tempC;
        counter += point.amount;
        result += weight;
    }
    return result / counter;

}

long LogProcessor::calculateViolationTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    long time = 0;
    for(auto& point : data)
        if(point.tooHot || point.tooCold)
            time += timeStep;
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