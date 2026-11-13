// logrepository.h
#ifndef LOGREPOSITORY_H
#define LOGREPOSITORY_H

#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include "data_structures.h"
#include "logprocessor.h"

// Owns the device's log dataset: the raw log, the chart's time-range filter window and
// the resulting filtered view, inspection markers, and the statistics/violation-time
// getters that are just views over this same data (previously scattered across
// UnifiedInfoStorage's "logs", "statistics" and "violation time" Q_PROPERTY groups —
// all genuinely about the one log dataset, not device identity/state, so kept together
// here rather than split further).
//
// Lives on the main thread; populated only via SerialManager's signals (queued
// automatically since sender lives on the worker thread), never written to directly
// from the worker thread — see architecture-before.md's "Threading — the central
// hazard" for why that mattered.
class LogRepository : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVector<Data::LogPoint> logData READ getLogData NOTIFY logsDataChanged)
    Q_PROPERTY(QVector<Data::LogPoint> filteredLogData READ getFilteredLogData NOTIFY logsDataChanged)

    Q_PROPERTY(QString logStartTime READ getLogStartTimeString NOTIFY logsStartTimeChanged)
    Q_PROPERTY(QString logEndTime READ getLogEndTimeString NOTIFY logsEndTimeChanged)
    Q_PROPERTY(QString logDuration READ getLogDurationString NOTIFY logsTimePeriodChanged)
    Q_PROPERTY(QString logCutStartTime READ getLogCutStartTimeString NOTIFY logsStartTimeChanged)
    Q_PROPERTY(QString logCutEndTime READ getLogCutEndTimeString NOTIFY logsEndTimeChanged)

    Q_PROPERTY(float minTemperature READ getMinTemperature NOTIFY logsDataChanged)
    Q_PROPERTY(float maxTemperature READ getMaxTemperature NOTIFY logsDataChanged)
    Q_PROPERTY(float averageTemperature READ getAverageTemperature NOTIFY logsDataChanged)
    Q_PROPERTY(float medianTemperature READ getMedianTemperature NOTIFY logsDataChanged)

    Q_PROPERTY(QString lastInspectionDate READ getLastInspectionDateString NOTIFY inspectionDatesChanged)

    Q_PROPERTY(QString violationTime READ getViolationTimeString NOTIFY logsDataChanged)
    Q_PROPERTY(QString overcoolingTime READ getOvercoolingTimeString NOTIFY logsDataChanged)
    Q_PROPERTY(QString overheatingTime READ getOverheatingTimeString NOTIFY logsDataChanged)
    Q_PROPERTY(QString normTime READ getNormTimeString NOTIFY logsDataChanged)
    Q_PROPERTY(QString underHumidTime READ getUnderHumidTimeString NOTIFY logsDataChanged)
    Q_PROPERTY(QString overHumidTime READ getOverHumidTimeString NOTIFY logsDataChanged)

public:
    explicit LogRepository(QObject *parent = nullptr);

    void setLogProcessor(std::unique_ptr<LogProcessor> processor);
    LogProcessor* logProcessor() const { return m_processor.get(); }

    QVector<Data::LogPoint> getLogData() const { return m_logs; }
    QVector<Data::LogPoint> getFilteredLogData() const { return m_logsCut; }
    // Full-resolution points for the slider-selected period: cut like the chart data
    // but NOT decimated. Reports (xlsx/journal/statistics) must use this -- exporting
    // m_logsCut shipped a ~120-point chart sample of a 4879-point measurement series
    // (one row every 41st minute) and computed journal means/violations from it.
    QVector<Data::LogPoint> getReportLogData() const { return m_logsReport; }
    QVector<Data::Inspection> getInspectionDateTimes() const { return m_inspectionDates; }

    // qint64, not long -- this exact QML-visible getter (called directly from
    // ChartsPage.qml's formatRangeTime()) was traced as the source of the
    // Windows-only "1943 to 1943" display bug: long is 32-bit on Windows, 64-bit on
    // Linux. See docs/claude/windows-epoch-forensics.md.
    Q_INVOKABLE qint64 getLogsStartTime() const { return m_logStartTime; }
    Q_INVOKABLE qint64 getLogsEndTime() const { return m_logEndTime; }

    QString getLogStartTimeString() const;
    QString getLogEndTimeString() const;
    QString getLogDurationString() const;
    QString getLogCutStartTimeString() const;
    QString getLogCutEndTimeString() const;
    // Most recent recorded inspection, or an empty string if none have been read yet.
    // The device protocol has no "write an arbitrary inspection date" capability — see
    // SerialManager::writeInspectionDate()'s doc comment — so this is read-only; the
    // write side is SerialProtocolDispatcher::writeInspectionDate(), which records an
    // inspection at the device's own current time.
    QString getLastInspectionDateString() const;

    // external=true selects the external-sensor columns (tempCOut/humidityOut) instead
    // of internal (tempCIn/humidityIn); default false preserves every pre-existing
    // call site's behavior. See LogProcessor's matching overloads.
    float getMinTemperature(bool external = false) const;
    float getMaxTemperature(bool external = false) const;
    float getAverageTemperature(bool external = false) const;
    float getMedianTemperature(bool external = false) const;
    float getMinHumidity(bool external = false) const;
    float getMaxHumidity(bool external = false) const;
    float getAverageHumidity(bool external = false) const;
    float getAverageWeightedHumidity(bool external = false) const;

    QString getViolationTimeString() const;
    // Raw minutes outside the norm range, for report decisions ("РЕЗУЛЬТАТ
    // РЕГИСТРАЦИИ") that must not depend on parsing the formatted string.
    qint64 getViolationMinutes() const;
    QString getOvercoolingTimeString() const;
    QString getOverheatingTimeString() const;
    QString getNormTimeString() const;
    QString getUnderHumidTimeString() const;
    QString getOverHumidTimeString() const;

public slots:
    // Wired to SerialManager::logDataReady via a small connecting lambda in
    // ApplicationContext that supplies the current control-range values (scoring needs
    // them, and LogRepository intentionally has no dependency on whoever owns control
    // ranges — see refactoring-plan.md).
    void setLogData(const QVector<Data::LogPoint>& data,
                     int tempInLower, int tempInUpper,
                     int humidInLower, int humidInUpper);
    // Wired to SerialManager::inspectionDatesReadFinished. Replaces the previous batch
    // instead of appending to it — the old UnifiedInfoStorage::addInspectionDateTime
    // grew unboundedly across repeated reads within one session (confirmed in
    // unified-storage-analysis.md cluster 7); a fresh read now means a fresh list,
    // matching how every other re-read in this app already behaves.
    void setInspectionDates(const QVector<Data::Inspection>& inspections);
    // Kept in sync with SerialProtocolDispatcher's own copy via the same
    // SerialManager::intervalReadFinished(int) signal both listen to — needed here for
    // the violation/norm-time calculations below, not worth a cross-object dependency
    // for one integer.
    void setMeasureInterval(int minutes) { m_measureInterval = minutes; }

    Q_INVOKABLE void setLogDataRange(double from, double to);
    // Resets every cached field back to empty/default -- wired to
    // SerialProtocolDispatcher::disconnected/failedToConnect in
    // ApplicationContext::initConnections() so old session's log data can't still
    // render as if it were current after a disconnect. See docs/claude/device-session.md.
    void clear();

signals:
    void logsDataChanged(const QVector<Data::LogPoint>& filteredLogs);
    void logsTimePeriodChanged();
    void logsStartTimeChanged(const QString& start);
    void logsEndTimeChanged(const QString& end);
    void inspectionDatesChanged();

private:
    void setLogTimePeriod(qint64 start, qint64 end);
    void updateFilteredLogs();
    void cutLogData(QVector<Data::LogPoint>& data) const;
    void decimateLogToSize(QVector<Data::LogPoint>& data) const;

    QString getDaysSuffix(int days) const;
    QString getHoursSuffix(int hours) const;
    QString getMinutesSuffix(int minutes) const;
    QString formatDuration(qint64 minutes) const;

    std::unique_ptr<LogProcessor> m_processor;

    QVector<Data::LogPoint> m_logs;
    QVector<Data::LogPoint> m_logsCut;
    QVector<Data::LogPoint> m_logsReport;
    QVector<Data::Inspection> m_inspectionDates;

    // qint64, not long -- see getLogsStartTime()/getLogsEndTime() above and
    // docs/claude/windows-epoch-forensics.md.
    qint64 m_logStartTime = 0;
    qint64 m_logEndTime = 0;
    double m_logDataStart = 0;
    double m_logDataEnd = 1;
    int m_measureInterval = 1;
};

#endif // LOGREPOSITORY_H
