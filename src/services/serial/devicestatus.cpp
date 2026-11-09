// devicestatus.cpp
#include "devicestatus.h"
#include "serialprotocoldispatcher.h"
#include "logging.h"

DeviceStatus::DeviceStatus(SerialManager *manager,
                           SerialProtocolDispatcher *dispatcher,
                           QObject *parent)
    : QObject(parent)
    , m_manager(manager)
{
    Q_ASSERT(m_manager != nullptr);
    Q_ASSERT(dispatcher != nullptr);

    connectManagerSignals();

    connect(dispatcher, &SerialProtocolDispatcher::deviceFound,
            this, &DeviceStatus::onDeviceFound);
    connect(dispatcher, &SerialProtocolDispatcher::disconnected,
            this, &DeviceStatus::resetDeviceStatus);
    connect(dispatcher, &SerialProtocolDispatcher::failedToConnect,
            this, &DeviceStatus::resetDeviceStatus);
    connect(dispatcher, &SerialProtocolDispatcher::logsReadFinished,
            this, &DeviceStatus::onLogsReadFinished);
}

void DeviceStatus::onDeviceFound(const QString &deviceType)
{
    m_connected = true;
    emit connectedChanged(true);
    m_modelDevice = deviceType;
    emit modelDeviceChanged(deviceType);
}

void DeviceStatus::onLogsReadFinished()
{
    m_dataReady = true;
    emit dataReadyChanged(true);
}

void DeviceStatus::setModelFromSdRead(const QString &modelType)
{
    setIdentityFromSdRead(modelType, QString(), QDate());
}

void DeviceStatus::setIdentityFromSdRead(const QString &modelType, const QString &serial,
                                         const QDate &verificationDate, bool force)
{
    // force=true is used when the card's device is NOT the one currently connected:
    // the SD report must then carry the card's model/serial/date, not the live
    // device's (otherwise a report for 212 №000022 took the serial/date of whatever
    // happened to be plugged in).
    if (m_connected && !force)
        return;
    m_modelDevice = modelType;
    emit modelDeviceChanged(modelType);
    if (!serial.isEmpty()) {
        m_sn = serial;
        emit snChanged(serial);
    }
    if (verificationDate.isValid()) {
        m_verificationDate = verificationDate;
        emit verificationDateChanged();
    }
}

QString DeviceStatus::modelDisplayName(const QString &modelCode)
{
    if (modelCode == QStringLiteral("102")) return QStringLiteral("ТМФЦ-102");
    if (modelCode == QStringLiteral("212")) return QStringLiteral("ТМФЦ-212");
    if (modelCode == QStringLiteral("si3k")) return QStringLiteral("СИ-3К");
    return modelCode;
}

void DeviceStatus::resetDeviceStatus()
{
    // A session can see multiple different devices connect one after another, not just
    // the same device reconnecting — every cached field must go back to a clean slate
    // here so the next deviceFound can't observe stale data left over from whichever
    // device was connected before.
    m_connected = false;
    emit connectedChanged(false);

    m_dataReady = false;
    emit dataReadyChanged(false);

    m_modelDevice.clear();
    emit modelDeviceChanged(m_modelDevice);
    m_sn.clear();
    emit snChanged(m_sn);
    m_fwVersion.clear();
    emit fwVersionChanged(m_fwVersion);

    m_deviceState = Device::NOP;
    emit deviceStateChanged();

    m_dateTime = QDateTime();
    emit dateTimeChanged();
    m_timezoneShift = 0;
    emit timezoneShiftChanged();
    m_measureInterval = 1;
    emit measureIntervalChanged();
    m_startDelay = 15;
    emit startDelayChanged();
    m_verificationDate = QDate();
    emit verificationDateChanged();

    m_currentRanges.clear();
    m_controlFlags = 0;
    m_inTemp = 0;
    m_outTemp = 0;
    m_inHumid = 0;
    m_outHumid = 0;
    emit measurementChanged();
}

void DeviceStatus::setDateTime(const QDateTime &dt)
{
    m_dateTime = dt;
    emit dateTimeChanged();
}

void DeviceStatus::setMeasureInterval(int minutes)
{
    m_measureInterval = minutes;
    emit measureIntervalChanged();
}

void DeviceStatus::setStartDelay(int minutes)
{
    m_startDelay = minutes;
    emit startDelayChanged();
}

void DeviceStatus::setDateTimeFromString(const QString &dateTime)
{
    QStringList dateTimeList = dateTime.split(" ");
    if (dateTimeList.size() < 2)
        return;

    QDate resultDate;
    QStringList date = dateTimeList[0].split("/");
    if (date.size() >= 3)
        resultDate.setDate(date[2].toInt(), date[1].toInt(), date[0].toInt());

    QTime resultTime;
    QStringList time = dateTimeList[1].split(":");
    if (time.size() >= 2)
        resultTime.setHMS(time[0].toInt(), time[1].toInt(), 0);

    if (!resultDate.isValid() || !resultTime.isValid()) {
        Logger::logWarning(QString("DeviceStatus: invalid date/time parsed from string: %1").arg(dateTime));
        return;
    }

    m_dateTime.setDate(resultDate);
    m_dateTime.setTime(resultTime);
    emit dateTimeChanged();
}

void DeviceStatus::setDateTimeNow()
{
    m_dateTime = QDateTime::currentDateTime();
    emit dateTimeChanged();
}

void DeviceStatus::applyDateTimeNow()
{
    m_dateTime = QDateTime::currentDateTime();
    emit dateTimeChanged();

    const QDateTime dt = m_dateTime;
    QMetaObject::invokeMethod(m_manager, [this, dt]() {
        m_manager->writeDateTime(dt);
    }, Qt::QueuedConnection);
}

int DeviceStatus::getControlRangeLower(Sensors::ReadingType type) const
{
    auto it = m_currentRanges.find(type);
    return it != m_currentRanges.end() ? it->first : 0;
}

int DeviceStatus::getControlRangeUpper(Sensors::ReadingType type) const
{
    auto it = m_currentRanges.find(type);
    return it != m_currentRanges.end() ? it->second : 0;
}

void DeviceStatus::setControlRangeLower(Sensors::ReadingType type, int limit)
{
    m_currentRanges[type].first = limit;
    Logger::logInfo("Set control range lower to " + QString::number(limit));
    emit controlRangesChanged(type, limit, getControlRangeUpper(type));
}

void DeviceStatus::setControlRangeUpper(Sensors::ReadingType type, int limit)
{
    m_currentRanges[type].second = limit;
    Logger::logInfo("Set control range upper to " + QString::number(limit));
    emit controlRangesChanged(type, getControlRangeLower(type), limit);
}

void DeviceStatus::setControlRange(Sensors::ReadingType type, int min, int max)
{
    m_currentRanges[type] = {min, max};
    Logger::logInfo("Set control range lower to " + QString::number(min));
    Logger::logInfo("Set control range upper to " + QString::number(max));
    emit controlRangesChanged(type, min, max);
}

float DeviceStatus::getMeasurement(Sensors::ReadingType type) const
{
    switch(type) {
    case Sensors::TemperatureIn:
        return m_inTemp;
    case Sensors::TemperatureOut:
        return m_outTemp;
    case Sensors::HumidityIn:
        return m_inHumid;
    case Sensors::HumidityOut:
        return m_outHumid;
    case Sensors::Flags:
        break;
    }
    return 0.0;
}

bool DeviceStatus::checkForViolation() const
{
    auto rangeTempIn = m_currentRanges[Sensors::TemperatureIn];
    auto rangeTempOut = m_currentRanges[Sensors::TemperatureOut];
    auto rangeHumidIn = m_currentRanges[Sensors::HumidityIn];
    auto rangeHumidOut = m_currentRanges[Sensors::HumidityOut];
    if(m_inTemp < rangeTempIn.first || m_inTemp > rangeTempIn.second)
        return true;
    if(m_outTemp < rangeTempOut.first || m_outTemp > rangeTempOut.second)
        return true;
    if(m_inHumid < rangeHumidIn.first || m_inHumid > rangeHumidIn.second)
        return true;
    if(m_outHumid < rangeHumidOut.first || m_outHumid > rangeHumidOut.second)
        return true;
    return false;
}

void DeviceStatus::applyDeviceSettings()
{
    QDateTime dt = m_dateTime;
    auto ranges = m_currentRanges;
    int interval = m_measureInterval;
    int delay = m_startDelay;
    QMetaObject::invokeMethod(m_manager, [this, dt, ranges, interval, delay]() {
        m_manager->writeAllSettings(dt, ranges, interval, delay);
    }, Qt::QueuedConnection);
}

void DeviceStatus::writeInspectionDate()
{
    QMetaObject::invokeMethod(m_manager, [this]() {
        m_manager->writeInspectionDate();
    }, Qt::QueuedConnection);
}

void DeviceStatus::connectManagerSignals()
{
    connect(m_manager, &SerialManager::serialNumberReadFinished,
            this, [this](const QString &sn) {
                m_sn = sn;
                emit snChanged(sn);
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::firmwareVersionReadFinished,
            this, [this](const QString &version) {
                m_fwVersion = version;
                emit fwVersionChanged(version);
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::controlRangeReadFinished,
            this, [this](Sensors::ReadingType type, int lower, int upper) {
                if (type == Sensors::Flags)
                    m_controlFlags = static_cast<uint8_t>(lower);
                else
                    m_currentRanges[type] = {lower, upper};
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::timezoneReadFinished,
            this, [this](int shift) {
                m_timezoneShift = static_cast<uint>(shift);
                emit timezoneShiftChanged();
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::startDelayReadFinished,
            this, [this](int minutes) {
                m_startDelay = minutes;
                emit startDelayChanged();
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::intervalReadFinished,
            this, [this](int minutes) {
                m_measureInterval = minutes;
                emit measureIntervalChanged();
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::dateTimeReadFinished,
            this, [this](const QDateTime &dt) {
                // m_dateTime still gets seeded here too -- it's the DevicePage date/
                // time input's edit buffer, and starting an edit from the device's
                // actual current time is the right default. It just no longer is the
                // only thing display-only consumers can bind to (see deviceDateTime).
                m_dateTime = dt;
                emit dateTimeChanged();
                m_deviceDateTime = dt;
                emit deviceDateTimeChanged();
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::deviceStateRead,
            this, [this](Device::DeviceState state, Device::DeviceState prevState) {
                // Same Sleeping->WaitingForCalibration collapsing rule that used to
                // live in UnifiedInfoStorage::setDeviceState — app-level state
                // interpretation, not device protocol parsing.
                Device::DeviceState mode = (state == Device::Sleeping || prevState == Device::Sleeping)
                                                ? Device::WaitingForCalibration
                                                : Device::Measurement;
                m_deviceState = mode;
                emit deviceStateChanged();
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::measurementRead,
            this, [this](Sensors::ReadingType type, float value) {
                switch(type) {
                case Sensors::TemperatureIn: m_inTemp = value; break;
                case Sensors::TemperatureOut: m_outTemp = value; break;
                case Sensors::HumidityIn: m_inHumid = static_cast<uint8_t>(value); break;
                case Sensors::HumidityOut: m_outHumid = static_cast<uint8_t>(value); break;
                case Sensors::Flags: break;
                }
                emit measurementChanged();
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::allControlRangesReadFinished,
            this, &DeviceStatus::allControlRangesRead,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::verificationDateReadFinished,
            this, [this](const QDate &date) {
                m_verificationDate = date;
                emit verificationDateChanged();
            }, Qt::QueuedConnection);
    connect(m_manager, &SerialManager::settingsWriteFinished,
            this, &DeviceStatus::settingsWriteFinished,
            Qt::QueuedConnection);
}
