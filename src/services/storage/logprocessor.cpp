// logprocessorsi3k.cpp
#include "logprocessor.h"

void LogProcessor::filterAnomalies(QVector<Data::LogPoint>& data)
{
    if (data.size() < 7) return;

    const float threshold = 10.0f;
    const int windowSize = 7;
    const float halfWindow = windowSize / 2;

    QVector<bool> toRemove(data.size(), false);

    for (int i = halfWindow; i < data.size() - halfWindow; ++i) {
        QVector<float> vals;
        vals.reserve(windowSize);
        for (int j = -halfWindow; j <= halfWindow; ++j)
            vals.append(data[i + j].tempC);
        std::sort(vals.begin(), vals.end());
        float median = vals[windowSize / 2];

        if (std::abs(data[i].tempC - median) > threshold)
            toRemove[i] = true;
    }

    for (int i = data.size() - 1; i >= 0; --i) {
        if (toRemove[i])
            data.removeAt(i);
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
    float minTemp = 0;
    for(auto& point : data) {
        minTemp = qMin(point.tempC, minTemp);
    }
    return minTemp;
}

float LogProcessor::calculateMaxTemperature(const QVector<Data::LogPoint>& data) const {
    float maxTemp = 0;
    for(auto& point : data)
        maxTemp = qMax(point.tempC, maxTemp);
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

float LogProcessor::calculateMedianTemperature(const QVector<Data::LogPoint>& data) const {
    return -1;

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
        if(!point.tooHot || point.tooCold)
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