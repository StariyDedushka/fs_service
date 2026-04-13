// logprocessor1xx.cpp
#include "logprocessor1xx.h"
#include <algorithm>
#include <cmath>
#include <QtMath>

void LogProcessor1xx::filterAnomalies(QVector<Data::LogPoint>& data)
{
    if (data.size() < 5) return;

    const float threshold = 10.0f;

    for (int i = data.size() - 3; i >= 2; --i) {
        float vals[5] = {
            data[i-2].tempC, data[i-1].tempC, data[i].tempC,
            data[i+1].tempC, data[i+2].tempC
        };
        std::sort(std::begin(vals), std::end(vals));

        if (std::abs(data[i].tempC - vals[2]) > threshold)
            data.removeAt(i);
    }
}

void LogProcessor1xx::decimateToSize(QVector<Data::LogPoint>& data, int targetSize)
{
    if (data.size() <= targetSize) return;

    int decimationRate = qRound(static_cast<double>(data.size()) / targetSize);
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
}