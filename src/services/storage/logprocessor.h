// logprocessorsi3k.h
#ifndef LOGPROCESSOR_H
#define LOGPROCESSOR_H

#include <QtCore>
#include <QtMath>
#include "data_structures.h"

class LogProcessor : public QObject
{
public:
    /**
     * @brief decimates a data point vector to the selected size
     * @param incoming data point vector to decimate
     * @param final desired data point amount
     */
    void decimateToSize(QVector<Data::LogPoint>& data, float targetSize = 120);

    // external=true selects tempCOut/humidityOut instead of tempCIn/humidityIn — added
    // for the report's "which sensor" toggle (ReportMetadata::isExternalSensor); default
    // false keeps every pre-existing call site's behavior unchanged.
    float calculateMinTemperature(const QVector<Data::LogPoint>& data, bool external = false) const;
    float calculateMaxTemperature(const QVector<Data::LogPoint>& data, bool external = false) const;
    float calculateAverageTemperature(const QVector<Data::LogPoint>& data, bool external = false) const;
    float calculateWeightedAverageTemperature(const QVector<Data::LogPoint>& data, bool external = false) const;

    float calculateMinHumidity(const QVector<Data::LogPoint>& data, bool external = false) const;
    float calculateMaxHumidity(const QVector<Data::LogPoint>& data, bool external = false) const;
    float calculateAverageHumidity(const QVector<Data::LogPoint>& data, bool external = false) const;
    float calculateWeightedAverageHumidity(const QVector<Data::LogPoint>& data, bool external = false) const;

    /**
     * @brief calculates the time of control intervals violation in the input vector
     * @param incoming vector of data points
     * @param minutes elapsed between each data point
     * @return the control interval violation time in minutes
     */
    // qint64, not long, for consistency with the rest of the duration/timestamp
    // pipeline (LogRepository::formatDuration() takes qint64) -- see
    // docs/claude/windows-epoch-forensics.md. These are minute-counts, not raw
    // epoch seconds, so 32-bit long wasn't at real overflow risk here the way the
    // epoch-second fields were, but there's no reason to keep a second, narrower
    // convention alongside the fixed one.
    qint64 calculateViolationTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    qint64 calculateNormTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    qint64 calculateOverheatTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    qint64 calculateOvercoolTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    qint64 calculateUnderHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const;
    qint64 calculateOverHumidTime(const QVector<Data::LogPoint>& data, int timeStep) const;

    int scoreInspectionPoints(QVector<Data::LogPoint>& data, QVector<Data::Inspection> inspectionPoints) const;


    int calculateIntervalViolationTime(const QVector<TableIntervals::RangeTableEntry>& data, double min, double max, int timeStep) const;

    /**
     * @brief scores the data points by comparing their data fields to a selected normal range
     * @details if the data point's field is out of normal range it gets marked as out of range
     * @param input vector of data points
     * @param minimum acceptable temperature
     * @param maximu acceptable temperature
     * @param minimum acceptable humidity
     * @param maximum acceptable humidity
     */
    void scoreRecords(QVector<Data::LogPoint>& data, float minTemp, float maxTemp, float minHumidity, float maxHumidity);
    /**
     * @brief decompresses logs in case they are encoded by SI-3K
     * @details SI-3K uses a special algorithm that merges data points with the exact same values.
     * Merged data looks like data points with an amount parameter that specifies the amount of
     * following data points with the exact same temperature value. This methods unpacks the data points
     * to separate them for further use.
     * @param compressed input vector
     * @param time interval in minutes between neighboring data points
     * @return uncompressed data point vector
     */
    QVector<Data::LogPoint> decompressLogs(const QVector<Data::LogPoint>& compressed, int measureInterval);

};

#endif // LOGPROCESSOR_H
