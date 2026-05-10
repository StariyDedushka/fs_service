// logprocessorsi3k.h
#ifndef LOGPROCESSOR_H
#define LOGPROCESSOR_H

#include <QtCore>
#include <QtMath>
#include "data_structures.h"

class LogProcessor : public QObject
{
public:
    // void filterAnomalies(QVector<Data::LogPoint>& data);
    void decimateToSize(QVector<Data::LogPoint>& data, float targetSize = 400);

    float calculateMinTemperature(const QVector<Data::LogPoint>& data) const;
    float calculateMaxTemperature(const QVector<Data::LogPoint>& data) const;
    float calculateAverageTemperature(const QVector<Data::LogPoint>& data) const;
    float calculateWeightedAverageTemperature(const QVector<Data::LogPoint>& data) const;

    float calculateMinHumidity(const QVector<Data::LogPoint>& data) const;
    float calculateMaxHumidity(const QVector<Data::LogPoint>& data) const;
    float calculateAverageHumidity(const QVector<Data::LogPoint>& data) const;
    float calculateWeightedAverageHumidity(const QVector<Data::LogPoint>& data) const;

    long calculateViolationTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateNormTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateOverheatTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateOvercoolTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateUnderHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateOverHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const;

    void scoreRecords(QVector<Data::LogPoint>& data, float minTemp, float maxTemp, float minHumidity, float maxHumidity);
    QVector<Data::LogPoint> decompressLogs(const QVector<Data::LogPoint>& compressed, int measureInterval);

};

#endif // LOGPROCESSOR_H
