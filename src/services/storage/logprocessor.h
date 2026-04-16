// logprocessorsi3k.h
#ifndef LOGPROCESSOR_H
#define LOGPROCESSOR_H

#include <QtCore>
#include <algorithm>
#include <cmath>
#include <QtMath>
#include "data_structures.h"

class LogProcessor : public QObject
{
public:
    void filterAnomalies(QVector<Data::LogPoint>& data);
    void decimateToSize(QVector<Data::LogPoint>& data, float targetSize = 200);

    float calculateMinTemperature(const QVector<Data::LogPoint>& data) const;
    float calculateMaxTemperature(const QVector<Data::LogPoint>& data) const;
    float calculateAverageTemperature(const QVector<Data::LogPoint>& data) const;
    float calculateMedianTemperature(const QVector<Data::LogPoint>& data) const;

    long calculateViolationTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateNormTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateOverheatTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    long calculateOvercoolTime(const QVector<Data::LogPoint>& data, int timeStep) const;

};

#endif // LOGPROCESSOR_H
