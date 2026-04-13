// logprocessorsi3k.cpp
#include "logprocessorsi3k.h"
#include <algorithm>
#include <cmath>
#include <QtMath>

void LogProcessorSi3k::filterAnomalies(QVector<Data::LogPoint>& data)
{
    if (data.size() < 7) return;

    const float threshold = 10.0f;
    const int windowSize = 7;
    const int halfWindow = windowSize / 2;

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

void LogProcessorSi3k::decimateToSize(QVector<Data::LogPoint>& data, int targetSize)
{
    if (data.size() <= targetSize) return;

    int decimationRate = qRound(static_cast<double>(data.size()) / targetSize);
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
}