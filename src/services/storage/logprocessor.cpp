// logprocessorsi3k.cpp
#include "logprocessor.h"

QVector<Data::LogPoint> LogProcessor::decompressLogs(const QVector<Data::LogPoint>& compressed, int measureInterval)
{
    // 102/212/SD produce one point per record (amount = 1, not interpolated), so the
    // result must be the input, point for point, with the SAME timestamps. The old
    // implementation started its loop at index 1, which silently dropped the first
    // measurement and labelled every remaining value with the PREVIOUS point's time —
    // visible in reports as "11 rows instead of 12" and values shifted by one interval
    // (16.08.2026 SD session: 12 raw points 15:43..15:54 became 11 points 15:43..15:53).
    //
    // SI-3K still packs several identical/interpolated points into one record via
    // amount/interpolated: those expand to `amount` points spaced by measureInterval,
    // starting at the record's own timestamp.
    QVector<Data::LogPoint> decompressed;
    if (compressed.isEmpty())
        return decompressed;
    decompressed.reserve(compressed.size());

    const qint64 stepSecs = qMax(1, measureInterval) * 60;

    for (int i = 0; i < compressed.size(); ++i) {
        const Data::LogPoint &point = compressed.at(i);
        const int count = qMax(1, static_cast<int>(point.amount));

        if (!point.interpolated) {
            for (int k = 0; k < count; ++k) {
                Data::LogPoint p = point;
                p.amount = 1;
                // amount == 1 must stay bit-exact: do not touch timestamp/values.
                if (count > 1) {
                    p.timestamp = point.timestamp
                                  + static_cast<quint64>(k) * static_cast<quint64>(stepSecs);
                }
                decompressed.append(p);
            }
            continue;
        }

        // Interpolated group: the record's value is the last point of the group;
        // intermediate values are interpolated from the previous record's value.
        const Data::LogPoint &prev = (i > 0) ? compressed.at(i - 1) : point;
        for (int k = 0; k < count; ++k) {
            Data::LogPoint p = point;
            p.amount = 1;
            const float fraction = static_cast<float>(k + 1) / static_cast<float>(count);
            p.tempCIn = prev.tempCIn + (point.tempCIn - prev.tempCIn) * fraction;
            p.humidityIn = prev.humidityIn + (point.humidityIn - prev.humidityIn) * fraction;
            p.tempCOut = prev.tempCOut + (point.tempCOut - prev.tempCOut) * fraction;
            p.humidityOut = prev.humidityOut + (point.humidityOut - prev.humidityOut) * fraction;
            p.timestamp = point.timestamp
                          + static_cast<quint64>(k) * static_cast<quint64>(stepSecs);
            decompressed.append(p);
        }
    }

    return decompressed;
}

void LogProcessor::scoreRecords(QVector<Data::LogPoint>& data, float minTemp, float maxTemp, float minHumidity, float maxHumidity) {
    const bool humidityControlled = (minHumidity != maxHumidity);
    for(auto& point : data) {
        point.tempCIn > maxTemp ? point.tooHot = true : point.tooHot = false;
        point.tempCIn < minTemp ? point.tooCold = true : point.tooCold = false;
        // Always reset the humidity flags, including when control is disabled --
        // otherwise a point reused from an earlier scoring pass could keep stale
        // tooDry/tooHumid=true and the report would claim a violation that no longer
        // applies.
        if(humidityControlled) {
            point.humidityIn > maxHumidity ? point.tooHumid = true : point.tooHumid = false;
            point.humidityIn < minHumidity ? point.tooDry = true : point.tooDry = false;
        } else {
            point.tooHumid = false;
            point.tooDry = false;
        }
    }
}


// keeps the amount of displayed on-screen points to a fixed sample size to eliminate lag
void LogProcessor::decimateToSize(QVector<Data::LogPoint>& data, float targetSize)
{
    if (data.size() <= targetSize) return;

    int decimationRate = qRound(static_cast<double>(data.size()) / targetSize);
    for (int i = data.size() - 1; i >= 0; i--) {
        // Keep index 0 and the LAST point: the chart axis/period must end at the same
        // timestamp as the report header. Previously a 4879-point session was sampled
        // every 41st point and the tail (indices not divisible by 41) was dropped, so
        // the axis ended 23:18 while the header said 23:57 (R6/R15).
        if (i % decimationRate != 0 && i != static_cast<int>(data.size()) - 1
            && !data.at(i).isInspectionPoint) {
            data.remove(i);
        }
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
        // Norm = no violation on EITHER channel; previously humidity flags were
        // ignored here, so every dry/humid point still counted as "norm" time.
        if(!point.tooHot && !point.tooCold && !point.tooDry && !point.tooHumid)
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
        if(point.tooDry) // below the lower humidity limit
            time += timeStep;
    return time;
}

qint64 LogProcessor::calculateOverHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const {
    qint64 time = 0;
    for(auto& point : data)
        if(point.tooHumid) // above the upper humidity limit
            time += timeStep;
    return time;
}