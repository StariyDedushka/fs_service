// logrepository.cpp
#include "logrepository.h"
#include "logging.h"
#include <algorithm>

LogRepository::LogRepository(QObject *parent)
    : QObject(parent)
    , m_processor(std::make_unique<LogProcessor>())
{
}

void LogRepository::setLogProcessor(std::unique_ptr<LogProcessor> processor)
{
    m_processor = std::move(processor);
    updateFilteredLogs();
}

QString LogRepository::getLogCutStartTimeString() const {
    return QDateTime::fromSecsSinceEpoch(m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataStart).toString("dd.MM.yyyy hh:mm:ss");
}

QString LogRepository::getLogCutEndTimeString() const {
    return QDateTime::fromSecsSinceEpoch(m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataEnd).toString("dd.MM.yyyy hh:mm:ss");
}

QString LogRepository::getLastInspectionDateString() const {
    if (m_inspectionDates.isEmpty())
        return QString();

    qint64 latest = m_inspectionDates.first().timeStart;
    for (const auto &inspection : m_inspectionDates)
        latest = std::max(latest, inspection.timeStart);

    return QDateTime::fromSecsSinceEpoch(latest).toString("dd.MM.yyyy hh:mm:ss");
}

QString LogRepository::getLogStartTimeString() const {
    return QDateTime::fromSecsSinceEpoch(m_logStartTime).toString("dd.MM.yyyy hh:mm:ss");
}

QString LogRepository::getLogEndTimeString() const {
    return QDateTime::fromSecsSinceEpoch(m_logEndTime).toString("dd.MM.yyyy hh:mm:ss");
}

QString LogRepository::getLogDurationString() const {
    qint64 durationSecs = m_logEndTime - m_logStartTime;
    qint64 hours = durationSecs / 3600;
    qint64 minutes = (durationSecs % 3600) / 60;
    qint64 seconds = durationSecs % 60;

    return QString("%1:%2:%3")
        .arg(hours, 2, 10, QChar('0'))
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}

float LogRepository::getMinTemperature(bool external) const {
    return m_processor->calculateMinTemperature(m_logsReport, external);
}

float LogRepository::getMaxTemperature(bool external) const {
    return m_processor->calculateMaxTemperature(m_logsReport, external);
}

float LogRepository::getAverageTemperature(bool external) const {
    return m_processor->calculateAverageTemperature(m_logsReport, external);
}

float LogRepository::getMedianTemperature(bool external) const {
    return m_processor->calculateWeightedAverageTemperature(m_logsReport, external);
}

float LogRepository::getMinHumidity(bool external) const {
    return m_processor->calculateMinHumidity(m_logsReport, external);
}

float LogRepository::getMaxHumidity(bool external) const {
    return m_processor->calculateMaxHumidity(m_logsReport, external);
}

float LogRepository::getAverageHumidity(bool external) const {
    return m_processor->calculateAverageHumidity(m_logsReport, external);
}

float LogRepository::getAverageWeightedHumidity(bool external) const {
    return m_processor->calculateWeightedAverageHumidity(m_logs, external);
}

QString LogRepository::getDaysSuffix(int days) const {
    if(days >= 20 || days <= 10) {
        days %= 10;
        if(days == 2 || days == 3 || days == 4)
            return "дня";
        else if(days == 1)
            return "день";
        else
            return "дней";
    } else
        return "дней";
}

QString LogRepository::getHoursSuffix(int hours) const {
    if(hours >= 20 || hours <= 10) {
        hours %= 10;
        if(hours == 2 || hours == 3 || hours == 4)
            return "часа";
        else if(hours == 1)
            return "час";
        else
            return "часов";
    } else
        return "часов";
}

QString LogRepository::getMinutesSuffix(int minutes) const {
    if(minutes >= 20 || minutes <= 10) {
        minutes %= 10;
        if(minutes == 2 || minutes == 3 || minutes == 4)
            return "минуты";
        else if(minutes == 1)
            return "минута";
        else
            return "минут";
    } else
        return "минут";
}

// Consolidates what were six byte-for-byte-identical formatting blocks in
// UnifiedInfoStorage (one per violation/norm-time getter) into one helper. Same
// arithmetic, same output for the same input — architecture-only deduplication.
QString LogRepository::formatDuration(qint64 minutesIn) const {
    qint64 minutes = minutesIn;
    qint64 hours = (minutes / 60) % 24;
    qint64 days = minutes / (24 * 60);
    minutes %= 60;

    QString daysString = getDaysSuffix(days);
    QString hoursString = getHoursSuffix(hours);
    QString minutesString = getMinutesSuffix(minutes);

    return QString("%1 %2, %3 %4, %5 %6")
        .arg(days)
        .arg(daysString)
        .arg(hours)
        .arg(hoursString)
        .arg(minutes)
        .arg(minutesString);
}

QString LogRepository::getViolationTimeString() const {
    return formatDuration(m_processor->calculateViolationTime(m_logsReport, m_measureInterval));
}

qint64 LogRepository::getViolationMinutes() const {
    return m_processor->calculateViolationTime(m_logsReport, m_measureInterval);
}

QString LogRepository::getUnderHumidTimeString() const {
    return formatDuration(m_processor->calculateUnderHumidTime(m_logsReport, m_measureInterval));
}

QString LogRepository::getOverHumidTimeString() const {
    return formatDuration(m_processor->calculateOverHumidTime(m_logsReport, m_measureInterval));
}

QString LogRepository::getOvercoolingTimeString() const {
    return formatDuration(m_processor->calculateOvercoolTime(m_logsReport, m_measureInterval));
}

QString LogRepository::getOverheatingTimeString() const {
    return formatDuration(m_processor->calculateOverheatTime(m_logsReport, m_measureInterval));
}

QString LogRepository::getNormTimeString() const {
    return formatDuration(m_processor->calculateNormTime(m_logsReport, m_measureInterval));
}

void LogRepository::setLogTimePeriod(qint64 start, qint64 end)
{
    m_logStartTime = start;
    m_logEndTime = end;
    Logger::logInfo(QString("LogRepository: set log time period: from %1 to %2")
                .arg(QDateTime::fromSecsSinceEpoch(start).toString("dd.MM.yyyy hh:mm:ss"))
                .arg(QDateTime::fromSecsSinceEpoch(end).toString("dd.MM.yyyy hh:mm:ss")));
    emit logsTimePeriodChanged();
    updateFilteredLogs();
}

void LogRepository::setLogDataRange(double from, double to)
{
    m_logDataStart = from;
    m_logDataEnd = to;
    updateFilteredLogs();
}

void LogRepository::setLogData(const QVector<Data::LogPoint>& data,
                               int tempInLower, int tempInUpper,
                               int humidInLower, int humidInUpper)
{
    if (data.isEmpty()) {
        Logger::logWarning("LogRepository::setLogData: empty data, skipping");
        return;
    }

    m_logs = m_processor->decompressLogs(data, m_measureInterval);

    if (m_logs.isEmpty()) {
        Logger::logWarning("LogRepository::setLogData: decompressLogs() returned zero points "
                           "from a non-empty input — bailing out before touching m_logStartTime/"
                           "m_logEndTime (calling .first()/.last() on empty data is undefined)");
        return;
    }

    // Low-noise safety net (fires only in the broken case, silent otherwise) — kept
    // permanently rather than removed after diagnosing the si3k slider bug (a device
    // reporting a 0-minute measure interval, now defended against in
    // SerialManager::readMeasureInterval()), since a degenerate start==end span breaks
    // the chart's range slider for any source, not just that one specific cause.
    if (m_logs.first().timestamp == m_logs.last().timestamp) {
        Logger::logWarning(QString("LogRepository::setLogData: all %1 decompressed point(s) share "
                                   "the exact same timestamp — the chart's time-range slider will "
                                   "have no visible effect on this data")
                                .arg(m_logs.size()));
    }

    setLogTimePeriod(m_logs.first().timestamp, m_logs.last().timestamp);
    m_processor->scoreRecords(m_logs, tempInLower, tempInUpper, humidInLower, humidInUpper);
    m_processor->scoreInspectionPoints(m_logs, m_inspectionDates);
    updateFilteredLogs();
}

void LogRepository::setInspectionDates(const QVector<Data::Inspection>& inspections)
{
    m_inspectionDates = inspections;
    Logger::logInfo(QString("LogRepository: set %1 inspection date(s)").arg(inspections.size()));
    emit inspectionDatesChanged();
}

void LogRepository::cutLogData(QVector<Data::LogPoint>& data) const
{
    for (int i = data.size() - 1; i >= 0; --i) {
        if (data[i].timestamp < m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataStart ||
            data[i].timestamp > m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataEnd) {
            data.remove(i);
        }
    }
}

void LogRepository::decimateLogToSize(QVector<Data::LogPoint>& data) const
{
    if (m_processor) {
        m_processor->decimateToSize(data);
    }
}

void LogRepository::clear()
{
    m_logs.clear();
    m_logsCut.clear();
    m_logsReport.clear();
    m_inspectionDates.clear();
    m_logStartTime = 0;
    m_logEndTime = 0;
    m_logDataStart = 0;
    m_logDataEnd = 1;
    emit logsDataChanged(m_logsCut);
    emit logsStartTimeChanged(getLogCutStartTimeString());
    emit logsEndTimeChanged(getLogCutEndTimeString());
    // ChartsPage.qml's range slider/date-range label are driven exclusively by this
    // signal (see its Connections { target: LogRepository } block) -- without it the
    // slider position and label stay frozen on stale pre-disconnect values even
    // though the underlying data is already gone.
    emit logsTimePeriodChanged();
    emit inspectionDatesChanged();
}

void LogRepository::updateFilteredLogs()
{
    m_logsReport = m_logs;
    cutLogData(m_logsReport);
    // The chart keeps a ~120-point sample for smooth rendering; everything the
    // reports export (xlsx rows, journal means, statistics) uses m_logsReport, the
    // SAME cut window at full resolution.
    m_logsCut = m_logsReport;
    decimateLogToSize(m_logsCut);
    emit logsDataChanged(m_logsCut);
    emit logsStartTimeChanged(getLogCutStartTimeString());
    emit logsEndTimeChanged(getLogCutEndTimeString());
}
