// unifiedinfostorage.cpp
#include "unifiedinfostorage.h"

UnifiedInfoStorage::UnifiedInfoStorage()
    : m_processor(std::make_unique<LogProcessor>())
{
}

UnifiedInfoStorage::UnifiedInfoStorage(std::unique_ptr<LogProcessor> processor)
    : m_processor(std::move(processor))
{
}

void UnifiedInfoStorage::setLogProcessor(std::unique_ptr<LogProcessor> processor)
{
    m_processor = std::move(processor);
    updateFilteredLogs();
}

int UnifiedInfoStorage::getControlRangeLower(Sensors::ReadingType type) const
{
    auto it = m_currentRanges.find(type);
    return it != m_currentRanges.end() ? it->first : 0;
}

int UnifiedInfoStorage::getControlRangeUpper(Sensors::ReadingType type) const
{
    auto it = m_currentRanges.find(type);
    return it != m_currentRanges.end() ? it->second : 0;
}

QString UnifiedInfoStorage::getLogCutStartTimeString() {
    return QDateTime::fromSecsSinceEpoch(m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataStart).toString("dd.MM.yyyy hh:mm:ss");
}

QString UnifiedInfoStorage::getLogCutEndTimeString() {
    return QDateTime::fromSecsSinceEpoch(m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataEnd).toString("dd.MM.yyyy hh:mm:ss");
}

QString UnifiedInfoStorage::getLogStartTimeString() {
    return QDateTime::fromSecsSinceEpoch(m_logStartTime).toString("dd.MM.yyyy hh:mm:ss");
}

QString UnifiedInfoStorage::getLogEndTimeString() {
    return QDateTime::fromSecsSinceEpoch(m_logEndTime).toString("dd.MM.yyyy hh:mm:ss");
}

QString UnifiedInfoStorage::getMeasureIntervalString() {
    return getMinutesSuffix(getMeasureInterval());
}

QString UnifiedInfoStorage::getStartDelayString() {
    return getMinutesSuffix(getStartDelay());
}

QString UnifiedInfoStorage::getLogDurationString() {
    qint64 durationSecs = m_logEndTime - m_logStartTime;
    qint64 hours = durationSecs / 3600;
    qint64 minutes = (durationSecs % 3600) / 60;
    qint64 seconds = durationSecs % 60;

    return QString("%1:%2:%3")
        .arg(hours, 2, 10, QChar('0'))
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}


float UnifiedInfoStorage::getMinTemperature() {
    return m_processor->calculateMinTemperature(m_logs);
}

float UnifiedInfoStorage::getMaxTemperature() {
    return m_processor->calculateMaxTemperature(m_logs);
}

float UnifiedInfoStorage::getAverageTemperature() {
    return m_processor->calculateAverageTemperature(m_logs);
}

float UnifiedInfoStorage::getMedianTemperature() {
    return m_processor->calculateWeightedAverageTemperature(m_logs);
}

float UnifiedInfoStorage::getMinHumidity() {
    return m_processor->calculateMinHumidity(m_logs);
}

float UnifiedInfoStorage::getMaxHumidity() {
    return m_processor->calculateMaxTemperature(m_logs);
}

float UnifiedInfoStorage::getAverageHumidity() {
    return m_processor->calculateAverageTemperature(m_logs);
}

float UnifiedInfoStorage::getAverageWeightedHumidity() {
    return m_processor->calculateWeightedAverageTemperature(m_logs);
}


QString UnifiedInfoStorage::getDaysSuffix(int days) {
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

QString UnifiedInfoStorage::getHoursSuffix(int hours) {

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

QString UnifiedInfoStorage::getMinutesSuffix(int minutes) {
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

QString UnifiedInfoStorage::getViolationTimeString() {
    long minutes = m_processor->calculateViolationTime(m_logs, m_measureInterval);
    long hours = minutes / 60;
    long days = minutes / (24 * 60);
    QString daysString;
    QString hoursString;
    QString minutesString;
    minutes %= 60;

    daysString = getDaysSuffix(days);
    hoursString = getHoursSuffix(hours);
    minutesString = getMinutesSuffix(minutes);

    return QString("%1 %2, %3 %4, %5 %6")
        .arg(days)
        .arg(daysString)
        .arg(hours)
        .arg(hoursString)
        .arg(minutes)
        .arg(minutesString);

}

QString UnifiedInfoStorage::getUnderHumidTimeString() {
    long minutes = m_processor->calculateUnderHumidTime(m_logs, m_measureInterval);
    long hours = minutes / 60;
    long days = minutes / (24 * 60);
    QString daysString;
    QString hoursString;
    QString minutesString;
    minutes %= 60;

    daysString = getDaysSuffix(days);
    hoursString = getHoursSuffix(hours);
    minutesString = getMinutesSuffix(minutes);

    return QString("%1 %2, %3 %4, %5 %6")
        .arg(days)
        .arg(daysString)
        .arg(hours)
        .arg(hoursString)
        .arg(minutes)
        .arg(minutesString);

}

QString UnifiedInfoStorage::getOverHumidTimeString() {
    long minutes = m_processor->calculateOverHumidTime(m_logs, m_measureInterval);
    long hours = minutes / 60;
    long days = minutes / (24 * 60);
    QString daysString;
    QString hoursString;
    QString minutesString;
    minutes %= 60;

    daysString = getDaysSuffix(days);
    hoursString = getHoursSuffix(hours);
    minutesString = getMinutesSuffix(minutes);

    return QString("%1 %2, %3 %4, %5 %6")
        .arg(days)
        .arg(daysString)
        .arg(hours)
        .arg(hoursString)
        .arg(minutes)
        .arg(minutesString);

}

QString UnifiedInfoStorage::getOvercoolingTimeString() {
    long minutes = m_processor->calculateOvercoolTime(m_logs, m_measureInterval);
    long hours = minutes / 60;
    long days = minutes / (24 * 60);
    QString daysString;
    QString hoursString;
    QString minutesString;
    minutes %= 60;

    daysString = getDaysSuffix(days);
    hoursString = getHoursSuffix(hours);
    minutesString = getMinutesSuffix(minutes);

    return QString("%1 %2, %3 %4, %5 %6")
        .arg(days)
        .arg(daysString)
        .arg(hours)
        .arg(hoursString)
        .arg(minutes)
        .arg(minutesString);
}

QString UnifiedInfoStorage::getOverheatingTimeString() {
    long minutes = m_processor->calculateOverheatTime(m_logs, m_measureInterval);
    long hours = minutes / 60;
    long days = minutes / (24 * 60);
    minutes %= 60;

    QString daysString;
    QString hoursString;
    QString minutesString;
    daysString = getDaysSuffix(days);
    hoursString = getHoursSuffix(hours);
    minutesString = getMinutesSuffix(minutes);

    return QString("%1 %2, %3 %4, %5 %6")
        .arg(days)
        .arg(daysString)
        .arg(hours)
        .arg(hoursString)
        .arg(minutes)
        .arg(minutesString);
}

QString UnifiedInfoStorage::getNormTimeString() {
    long minutes = m_processor->calculateNormTime(m_logs, m_measureInterval);
    long hours = minutes / 60;
    long days = minutes / (24 * 60);
    QString daysString;
    QString hoursString;
    QString minutesString;
    minutes %= 60;

    daysString = getDaysSuffix(days);
    hoursString = getHoursSuffix(hours);
    minutesString = getMinutesSuffix(minutes);

    return QString("%1 %2, %3 %4, %5 %6")
        .arg(days)
        .arg(daysString)
        .arg(hours)
        .arg(hoursString)
        .arg(minutes)
        .arg(minutesString);
}

std::tuple<int8_t, int8_t, uint8_t, uint8_t, int8_t, int8_t, uint8_t, uint8_t>
UnifiedInfoStorage::getRangeFor211()
{
    return std::make_tuple(
        m_inTempLower, m_inTempUpper,
        m_inHumidLower, m_inHumidUpper,
        m_outTempLower, m_outTempUpper,
        m_outHumidLower, m_outHumidUpper
        );
}

void UnifiedInfoStorage::setTemperature(float t)
{
    m_temperature = t;
}

void UnifiedInfoStorage::setHumid(float h)
{
    m_humidityIn = h;
}

void UnifiedInfoStorage::setVerificationDate(const QDate& d)
{
    m_verificationDate = d;
}

void UnifiedInfoStorage::setModelDevice(const QString& deviceModel)
{
    m_modelDevice = deviceModel;
    emit activeDeviceChanged(deviceModel);
}

void UnifiedInfoStorage::setFwVersion(const QString& fw)
{
    m_fwVersion = fw;
    emit fwVersionChanged();
}

void UnifiedInfoStorage::setSn(const QString& sn)
{
    m_serialNumber = sn;
    emit snChanged();
}

void UnifiedInfoStorage::setControlRangeLower(Sensors::ReadingType type, int limit)
{
    m_currentRanges[type].first = limit;
    Logger::logInfo("Set control range lower to " + QString::number(limit));
    emit controlRangesChanged(type, limit, getControlRangeUpper(type));
}

void UnifiedInfoStorage::setControlRangeUpper(Sensors::ReadingType type, int limit)
{
    m_currentRanges[type].second = limit;
    Logger::logInfo("Set control range upper to " + QString::number(limit));
    emit controlRangesChanged(type, getControlRangeLower(type), limit);
}

void UnifiedInfoStorage::setControlRange(Sensors::ReadingType type, int min, int max)
{
    m_currentRanges[type] = {min, max};
    Logger::logInfo("Set control range lower to " + QString::number(min));
    Logger::logInfo("Set control range upper to " + QString::number(max));
    emit controlRangesChanged(type, min, max);
}

void UnifiedInfoStorage::setDateTime(const QDateTime& dt)
{
    m_dateTime = dt;
    emit dateTimeChanged();
}

void UnifiedInfoStorage::setDateTime(const QString& dt)
{
    QDate resultDate;
    QTime resultTime;
    QStringList dateTimeList = dt.split(" ");

    if (dateTimeList.size() >= 2) {
        QStringList date = dateTimeList[0].split("/");
        if (date.size() >= 3) {
            resultDate.setDate(date[0].toUInt(), date[1].toUInt(), date[2].toUInt());
        }

        QStringList time = dateTimeList[1].split(":");
        if (time.size() >= 2) {
            resultTime.setHMS(time[0].toUInt(), time[1].toUInt(), 0);
        }

        m_dateTime.setDate(resultDate);
        m_dateTime.setTime(resultTime);
        emit dateTimeChanged();
    }
}

void UnifiedInfoStorage::setDate(const QString& date)
{
    QDate resultDate;
    QStringList dateList = date.split("/");
    if (dateList.size() >= 3) {
        resultDate.setDate(dateList[2].toUInt(), dateList[1].toUInt(), dateList[0].toUInt());
        m_dateTime.setDate(resultDate);
        emit dateChanged();
    }
}

void UnifiedInfoStorage::setTime(const QString& time)
{
    QTime resultTime;
    QStringList timeList = time.split(":");
    if (timeList.size() >= 2) {
        resultTime.setHMS(timeList[0].toUInt(), timeList[1].toUInt(), 0);
        m_dateTime.setTime(resultTime);
        emit timeChanged();
    }
}

void UnifiedInfoStorage::setDateTimeNow()
{
    m_dateTime.setDate(QDate::currentDate());
    m_dateTime.setTime(QTime::currentTime());
    emit dateTimeChanged();
}

void UnifiedInfoStorage::setMeasureInterval(int minutes)
{
    m_measureInterval = minutes;
    emit intervalChanged();
}

void UnifiedInfoStorage::setStartDelay(int minutes)
{
    m_startDelay = minutes;
    emit startDelayChanged();
}

void UnifiedInfoStorage::setLogTimePeriod(long start, long end)
{
    m_logStartTime = start;
    m_logEndTime = end;
    Logger::logInfo(QString("Storage: set log time period: from %1 to %2")
                .arg(QDateTime::fromSecsSinceEpoch(start).toString("dd.MM.yyyy hh:mm:ss"))
                .arg(QDateTime::fromSecsSinceEpoch(end).toString("dd.MM.yyyy hh:mm:ss")));
    emit logsTimePeriodChanged();
    updateFilteredLogs();
}

void UnifiedInfoStorage::setLogDataRange(double from, double to)
{
    m_logDataStart = from;
    m_logDataEnd = to;
    updateFilteredLogs();
}

void UnifiedInfoStorage::setLocation(const QString& place)
{
    m_location = place;
}

void UnifiedInfoStorage::setResponsible(const QString& name)
{
    m_responsible = name;
}

void UnifiedInfoStorage::setCompany(const QString& company)
{
    m_companyName = company;
}

void UnifiedInfoStorage::setTimezone(int shift)
{
    m_timezoneShift = shift;
    emit timezoneChanged();
}

void UnifiedInfoStorage::setDeviceInfo(const QByteArray& info)
{
    m_deviceInfo = info;
}

void UnifiedInfoStorage::setVolumeLevel(uint8_t level)
{
    m_volumeLevel = level;
}

void UnifiedInfoStorage::setBlockSizeValue(uint32_t size)
{
    m_blockSizeValue = size;
}

void UnifiedInfoStorage::setDataBlock(const QByteArray& db)
{
    m_dataBlock = db;
}

void UnifiedInfoStorage::setRangeValue(uint8_t range)
{
    m_rangeValue = range;
}

void UnifiedInfoStorage::setControlSettings(std::array<bool, 9> array)
{
    m_controlSettings = array;
}

void UnifiedInfoStorage::setControlStatus(bool status) {
    m_isControlled = status;
}


void UnifiedInfoStorage::setRangeFor211(int8_t InTempLower, int8_t InTempUpper,
                                        uint8_t InHumidLower, uint8_t InHumidUpper,
                                        int8_t OutTempLower, int8_t OutTempUpper,
                                        uint8_t OutHumidLower, uint8_t OutHumidUpper)
{
    m_inTempLower = InTempLower;
    m_inTempUpper = InTempUpper;
    m_inHumidLower = InHumidLower;
    m_inHumidUpper = InHumidUpper;
    m_outTempLower = OutTempLower;
    m_outTempUpper = OutTempUpper;
    m_outHumidLower = OutHumidLower;
    m_outHumidUpper = OutHumidUpper;
}

// ==================== CONTROL FLAGS ====================
void UnifiedInfoStorage::setControlFlags(uint8_t flags)
{
    m_controlFlags = flags;
}

uint8_t UnifiedInfoStorage::getControlFlags() const
{
    return m_controlFlags;
}

bool UnifiedInfoStorage::getControlFlag(int index) const
{
    if (index < 1 || index > 8) return false;
    return (m_controlFlags >> (index - 1)) & 0x01;
}

void UnifiedInfoStorage::setControlFlag(int index, bool value)
{
    if (index < 1 || index > 8) return;
    if (value) {
        m_controlFlags |= (1 << (index - 1));
    } else {
        m_controlFlags &= ~(1 << (index - 1));
    }
}


// ==================== CONTROL RANGES 8 (212) ====================
void UnifiedInfoStorage::setInnerTempRange(int lower, int upper)
{
    m_inTempLower = lower;
    m_inTempUpper = upper;
}

int UnifiedInfoStorage::getInnerTempLower() const
{
    return m_inTempLower;
}

int UnifiedInfoStorage::getInnerTempUpper() const
{
    return m_inTempUpper;
}

void UnifiedInfoStorage::setOuterTempRange(int lower, int upper)
{
    m_outTempLower = lower;
    m_outTempUpper = upper;
}

int UnifiedInfoStorage::getOuterTempLower() const
{
    return m_outTempLower;
}

int UnifiedInfoStorage::getOuterTempUpper() const
{
    return m_outTempUpper;
}

void UnifiedInfoStorage::setInnerHumidRange(int lower, int upper)
{
    m_inHumidLower = lower;
    m_inHumidUpper = upper;
}

int UnifiedInfoStorage::getInnerHumidLower() const
{
    return m_inHumidLower;
}

int UnifiedInfoStorage::getInnerHumidUpper() const
{
    return m_inHumidUpper;
}

void UnifiedInfoStorage::setOuterHumidRange(int lower, int upper)
{
    m_outHumidLower = lower;
    m_outHumidUpper = upper;
}

int UnifiedInfoStorage::getOuterHumidLower() const
{
    return m_outHumidLower;
}

int UnifiedInfoStorage::getOuterHumidUpper() const
{
    return m_outHumidUpper;
}

void UnifiedInfoStorage::setSensorType211(bool isInner)
{
    m_isInnerSensor = isInner;
}

void UnifiedInfoStorage::setLogData(const QVector<Data::LogPoint>& data)
{
    if (data.isEmpty()) {
        Logger::logWarning("setLogData: empty data, skipping");
        return;
    }

    m_logs = m_processor->decompressLogs(data, m_measureInterval);
    setLogTimePeriod(m_logs.first().timestamp, m_logs.last().timestamp);
    m_processor->scoreRecords(m_logs,
                              getControlRangeLower(Sensors::TemperatureIn),
                              getControlRangeUpper(Sensors::TemperatureIn),
                              getControlRangeLower(Sensors::HumidityIn),
                              getControlRangeUpper(Sensors::HumidityIn));
    dumpLogs(m_logs);
    updateFilteredLogs();
}

void UnifiedInfoStorage::dumpLogs(const QVector<Data::LogPoint>& data) {
    QFile file("logs_dump.txt");
    if(file.open(QIODevice::WriteOnly)) {
        QTextStream stream(&file);
        for(int i = 0; i < data.size() - 1; i++) {
            stream << data.at(i).tempCIn << ' '
                   << data.at(i).amount
                   << "tooDry?" << data.at(i).tooDry
                   << "tooHumid?" << data.at(i).tooHumid
                   << "tooCold?" << data.at(i).tooCold
                   << "tooHot?" << data.at(i).tooHot << '\n';
        }
        file.close();
    }
}

void UnifiedInfoStorage::decimateLogToSize(QVector<Data::LogPoint>& data)
{
    if (m_processor) {
        m_processor->decimateToSize(data);
    }
}

void UnifiedInfoStorage::cutLogData(QVector<Data::LogPoint>& data)
{
    for (int i = data.size() - 1; i >= 0; --i) {
        if (data[i].timestamp < m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataStart ||
            data[i].timestamp > m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataEnd) {
            data.remove(i);
        }
    }
}

void UnifiedInfoStorage::updateFilteredLogs()
{
    m_logsCut = m_logs;
    cutLogData(m_logsCut);
    decimateLogToSize(m_logsCut);
    emit logsDataChanged(m_logsCut);
    emit logsStartTimeChanged(getLogCutStartTimeString());
    emit logsEndTimeChanged(getLogCutEndTimeString());
}