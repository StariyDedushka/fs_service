// serialmanager.cpp
#include "serialmanager.h"
#include <QFile>
#include <QThread>

SerialManager::SerialManager(UnifiedInfoStorage *storage, QObject *parent)
    : QObject(parent)
    , m_serialPort(nullptr)
    , m_storage(storage)
{
    connect(this, &SerialManager::deviceFound, this, [this](const QString&) {
        setupPollTimer();
    });
    connect(this, &SerialManager::readingStarted, this, &SerialManager::stopPollTimer);
    connect(this, &SerialManager::readingFinished, this, &SerialManager::setupPollTimer);
}

SerialManager::~SerialManager()
{
    closeSerialPort();
    delete m_serialPort;
    delete m_pollTimer;
}

void SerialManager::setupPollTimer()
{
    if(m_pollTimer)
        return;
    m_pollTimer = new QTimer();
    m_pollTimer->setInterval(8 * 1000); // 8 seconds
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readTempHumid);
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readDateTimeFromDevice);
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::pollPorts);

    connect(this, &SerialManager::disconnected, this, &SerialManager::stopPollTimer);
    m_pollTimer->start();
}

void SerialManager::stopPollTimer()
{
    if(!m_pollTimer) return;
    m_pollTimer->stop();
    disconnect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readTempHumid);
    disconnect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readDateTimeFromDevice);
    delete m_pollTimer;
    m_pollTimer = nullptr;
}

void SerialManager::dumpLogsRaw(const QByteArray& raw)
{
    QFile file("logs_dump.bin");
    if(!file.open(QIODevice::WriteOnly)) {
        Logger::logWarning("Couldn't open the file for the raw log dump");
        return;
    }
    file.write(raw);
    file.close();
}

void SerialManager::setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol)
{
    m_protocol = std::move(protocol);
    if (m_protocol) {
        Logger::logInfo(QString("Protocol set: %1").arg(m_protocol->type()));
    }
}

QString SerialManager::type() const
{
    return m_protocol ? m_protocol->type() : QString();
}

uint8_t SerialManager::portNumber() const
{
    if (!m_serialPort) return 0;
    QString port = m_serialPort->portName();
    QString numberPort;
    for (int i = 3; i < port.size(); ++i) {
        numberPort += port[i];
    }
    return numberPort.toUInt();
}


bool SerialManager::pollPorts() {
    if(m_serialPort->isOpen()) {
        readDeviceState();
        return true;
    }
    return false;
}

void SerialManager::initComPort()
{
    if (thread() != QThread::currentThread()) {
        qWarning() << "initComPort called from wrong thread!";
        QMetaObject::invokeMethod(this, &SerialManager::initComPort, Qt::QueuedConnection);
        return;
    }

    if (m_serialPort) {
        qDebug() << "Serial port already initialized";
        return;
    }

    m_serialPort = new QSerialPort(this);
    m_serialPort->setBaudRate(QSerialPort::Baud9600);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::TwoStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);

    connect(m_serialPort, &QSerialPort::errorOccurred, this, &SerialManager::handlePortError);

    Logger::logInfo("Initialized COM port");
}

void SerialManager::setPortOpen(const QString& port) {
    if(!m_protocol)
        return;
    m_serialPort->setPortName(port);
    if(!m_serialPort->open(QIODevice::ReadWrite)) {
        Logger::logError("Couldn't force open serial port in SerialManager");
        return;
    }
    emit deviceFound(m_protocol->type(), port);
    Logger::logInfo("Force opened a serial port with an id of " + port);
}

bool SerialManager::autoSearchComPorts()
{
    if (!m_protocol) {
        Logger::logError("No protocol set");
        return false;
    }

    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        m_serialPort->setPortName(info.portName());
        if (m_serialPort->open(QIODevice::ReadWrite)) {
            if (identifyDevice()) {
                emit deviceFound(m_protocol->type(), info.portName());
                return true;
            }
            m_serialPort->close();
        }
    }
    emit failedToConnect();
    Logger::logError("autoSearchComPorts found no devices");
    return false;
}

void SerialManager::manualPortConnect()
{
    if (!m_protocol) return;
    if (m_serialPort->open(QIODevice::ReadWrite)) {
        if (identifyDevice()) {
            updateAllData();
        }
    }
}

void SerialManager::closeSerialPort()
{
    if (m_serialPort && m_serialPort->isOpen()) {
        resetSpeed();
        m_serialPort->clear(QSerialPort::AllDirections);
        m_serialPort->close();
        emit disconnected();
    }
}

bool SerialManager::identifyDevice()
{
    if (!m_serialPort->isOpen() || !m_protocol) return false;

    QByteArray command = m_protocol->buildHandshakeCommand();
    QByteArray response = requestData(command, 70, 600);
    QByteArray stateRaw = requestData(m_protocol->buildReadStateCommand());

    if (!m_protocol->isValidHandshakeResponse(response) /*&& !tryRecoverFromSpeedConflict()*/) {
        Logger::logWarning("Handshake failed");
        return false;
    }
    QString deviceType = m_protocol->parseDeviceType(response);
    m_storage->setModelDevice(deviceType);
    Logger::logInfo(QString("Device identified: %1").arg(deviceType));

    Device::DeviceState deviceState = static_cast<Device::DeviceState>(m_protocol->parseDeviceState(stateRaw));
    m_storage->setDeviceState(deviceState, m_storage->getDeviceState());
    Logger::logInfo(QString("Device state: %1").arg(deviceState));
    return true;
}

bool SerialManager::tryRecoverFromSpeedConflict() {

    Logger::logWarning("Found a possible speed conflict. Trying to recover...");
    auto checkResponse = [=]() -> bool {
        for(int i = 0; i < 3; i++) {
            auto handshakeCommand = m_protocol->buildHandshakeCommand();
            auto response = requestData(handshakeCommand, 70, 400);
            if(m_protocol->isValidHandshakeResponse(response)) {
                Logger::logInfo("Succesfully recovered.");
                return true;
            }
        }
        return false;
    };
    setHighBaudRate();
    checkResponse();

    resetSpeed();
    if(checkResponse())
        return true;
    return false;
}

QByteArray SerialManager::requestData(const QByteArray &commands,
                                      int interPacketTimeoutMs,
                                      int globalTimeoutMs)
{
    if (!m_serialPort || !m_serialPort->isOpen()) {
        Logger::logError("requestData: port is not open");
        return {};
    }

    QByteArray result;
    QList<QByteArray> commandList = splitCommands(commands);

    for (int i = 0; i < commandList.size(); ++i) {
        m_serialPort->clear(QSerialPort::Input);

        qint64 written = m_serialPort->write(commandList[i]);
        if (written != commandList[i].size()) {
            Logger::logWarning(QString("Write failed: wrote %1 of %2 bytes")
                                   .arg(written).arg(commandList[i].size()));
        }

        if (!m_serialPort->waitForBytesWritten(500)) {
            Logger::logWarning("Bytes written timeout");
        }

        QThread::msleep(40);
        QDeadlineTimer deadline(globalTimeoutMs);

        if (!m_serialPort->waitForReadyRead(globalTimeoutMs)) {
            Logger::logWarning("No response received");
            Logger::logWarning(QString("Port error: %1").arg(m_serialPort->errorString()));
            m_serialPort->clear(QSerialPort::Input);
            continue;
        }

        while (!deadline.hasExpired()) {
            QByteArray response = m_serialPort->readAll();
            if(m_protocol->parseForError(response))
                Logger::logWarning("Received an error response");
            result.append(response);
            if (!m_serialPort->waitForReadyRead(interPacketTimeoutMs)) {
                break;
            }
        }
    }
    return result;
}

QList<QByteArray> SerialManager::splitCommands(const QByteArray& commands)
{
    QList<QByteArray> commandList;
    const int commandSize = 7;  // фиксированный размер команды: F0 EA E5 CMD D1 D2 CS

    for (int i = 0; i < commands.size(); i += commandSize) {
        int remaining = commands.size() - i;
        if (remaining < commandSize) {
            Logger::logWarning(QString("splitCommands: partial command at offset %1, size %2").arg(i).arg(remaining));
            break;
        }
        commandList.append(commands.mid(i, commandSize));
    }

    return commandList;
}

void SerialManager::sendCommands(const QByteArray &commands)
{
    QList<QByteArray> commandList = splitCommands(commands);
    for(int i = 0; i < commandList.size(); ++i) {
        if (m_serialPort->isOpen()) {
            m_serialPort->write(commandList[i]);
            m_serialPort->waitForBytesWritten(500);
            QThread::msleep(70);
        }
    }
}

void SerialManager::handleReadyRead()
{
}

void SerialManager::handlePortError(QSerialPort::SerialPortError error)
{
    // QString errorStr;
    // switch(error) {
    // case QSerialPort::NoError:
    //     errorStr = "Нет ошибки";
    //     break;
    // case QSerialPort::DeviceNotFoundError:
    //     errorStr = "Устройство не найдено";
    //     break;
    // case QSerialPort::PermissionError:
    //     errorStr = "Ошибка доступа (нет прав)";
    //     break;
    // case QSerialPort::OpenError:
    //     errorStr = "Ошибка открытия порта (уже открыт?)";
    //     break;
    // case QSerialPort::NotOpenError:
    //     errorStr = "Порт не открыт";
    //     break;
    // case QSerialPort::WriteError:
    //     errorStr = "Ошибка записи";
    //     break;
    // case QSerialPort::ReadError:
    //     errorStr = "Ошибка чтения";
    //     break;
    // case QSerialPort::ResourceError:
    //     errorStr = "Ошибка ресурса (устройство отключено)";
    //     break;
    // case QSerialPort::UnsupportedOperationError:
    //     errorStr = "Операция не поддерживается";
    //     break;
    // case QSerialPort::UnknownError:
    //     errorStr = "Неизвестная ошибка";
    //     break;
    // case QSerialPort::TimeoutError:
    //     errorStr = "Таймаут операции";
    //     break;
    // default:
    //     errorStr = "Неизвестный код ошибки";
    //     break;
    // }
    // Logger::logError(errorStr);
}

void SerialManager::writeDateTime()
{
    if (!m_protocol) return;
    QByteArray commands = m_protocol->buildSetDateTimeCommands(m_storage->getDateTime());
    sendCommands(commands);
}

void SerialManager::writeControlRange()
{
    if (!m_protocol) return;

    std::map<Sensors::ReadingType, std::pair<int, int>> ranges;

    QList<Sensors::ReadingType> types = {
        Sensors::TemperatureIn,
        Sensors::TemperatureOut,
        Sensors::HumidityIn,
        Sensors::HumidityOut
    };

    for (const auto &type : types) {
        if (m_protocol->hasControlRange(type)) {
            int lower = m_storage->getControlRangeLower(type);
            int upper = m_storage->getControlRangeUpper(type);
            if (lower != 0 || upper != 0) {
                ranges[type] = {lower, upper};
            }
        }
    }

    if (ranges.empty()) {
        Logger::logWarning("No control ranges to write");
        return;
    }

    QByteArray commands = m_protocol->buildWriteControlSettingsCommand(ranges);
    sendCommands(commands);
    Logger::logInfo("Control settings written successfully");
}

void SerialManager::writeMeasureInterval()
{
    if (!m_protocol) return;
    QByteArray command = m_protocol->buildWriteEepromCommand(
        static_cast<uint8_t>(m_storage->getMeasureInterval()),
        m_protocol->getMeasureIntervalEeprom());
    sendCommands(command);
}

void SerialManager::writeStartDelay()
{
    if (!m_protocol) return;
    QByteArray command = m_protocol->buildWriteEepromCommand(
        static_cast<uint8_t>(m_storage->getStartDelay()),
        m_protocol->getStartDelayEeprom());
    sendCommands(command);
    Logger::logInfo(QString("Writing start delay: %1").arg(m_storage->getStartDelay()));
}

void SerialManager::writeAllSettings()
{
    writeDateTime();
    writeControlRange();
    writeMeasureInterval();
    writeStartDelay();
    writeInspectionDate();
    emit settingsWriteFinished();
}

void SerialManager::readControlFlags()
{
    if (!m_protocol) return;

    const uint8_t addr = m_protocol->getControlFlagsEeprom();
    const uint8_t len = m_protocol->getControlFlagsEepromLength();

    QByteArray buf;
    for (int i = 0; i < len; ++i) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(addr + i);
        QByteArray response = requestData(cmd, 80, 6000);
        if (response.isEmpty()) {
            Logger::logError("Failed to read control flags");
            return;
        }
        buf.append(response);
    }

    uint8_t flags = m_protocol->parseControlFlags(buf);
    m_storage->setControlFlags(flags);

    QString flagsStr;
    for (int i = 0; i < 8; ++i) {
        if (flags & (1 << i)) {
            flagsStr += QString(" %1").arg(i + 1);
        }
    }
    Logger::logInfo(QString("Control flags read: 0x%1 (channels:%2)")
                        .arg(flags, 2, 16, QChar('0'))
                        .arg(flagsStr.isEmpty() ? " none" : flagsStr));

    emit controlRangeReadFinished(Sensors::Flags, flags, flags);
}

void SerialManager::readControlRanges()
{
    if (!m_protocol) return;

    QByteArray cmd = m_protocol->buildControlRangeReadCommand();
    Logger::logInfo(QString("ControlRange cmd hex: %1").arg(QString(cmd.toHex(' '))));

    QByteArray response = requestData(cmd, 60, 2000);
    Logger::logInfo(QString("ControlRange response hex: %1 (size=%2)").arg(QString(response.toHex(' '))).arg(response.size()));

    if (response.isEmpty()) {
        Logger::logError("Reading control ranges failed: empty");
        return;
    }

    QList<Sensors::ReadingType> types {
        Sensors::TemperatureIn,
        Sensors::TemperatureOut,
        Sensors::HumidityIn,
        Sensors::HumidityOut
    };

    uint8_t counter = 0;
    for(const auto type : types) {
        if(m_protocol->hasControlRange(type)) {
            auto [lower, upper] = m_protocol->parseControlRange(type, response);
            m_storage->setControlRange(type, lower, upper);
            m_storage->setControlStatus(true);
            if(lower == 0 && upper == 0)
                counter++;
            emit controlRangeReadFinished(type, lower, upper);
        }
    }

    if(counter == types.size())
        m_storage->setControlStatus(false);
    else
        m_storage->setControlStatus(true);

    emit allControlRangesReadFinished();
}

void SerialManager::readControlRange()
{
    if (!m_protocol) return;

    if (m_protocol->supportsControlFlags()) {
        readControlFlags();
    }
    else if (m_protocol->supportsControlRanges()) {
        readControlRanges();
    }
    else {
        Logger::logWarning("Protocol doesn't support any control settings");
    }
}

void SerialManager::readTimezone()
{
    if (!m_protocol) return;

    if (m_protocol->getTimezoneEepromLength() == 0) {
        Logger::logInfo("Protocol doesn't support timezone");
        emit timezoneReadFinished();
        return;
    }

    QByteArray allData;
    for (int i = 0; i < m_protocol->getTimezoneEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(m_protocol->getTimezoneEepromStart() + i);
        QByteArray response = requestData(cmd, 50, 800);
        allData.append(response);
    }

    if (!allData.isEmpty()) {
        int tz = m_protocol->parseTimezone(allData);
        m_storage->setTimezone(tz);
        emit timezoneReadFinished();
    }
}

void SerialManager::readInspectionDate()
{
    if (!m_protocol) return;

    QByteArray sizeCmd = m_protocol->buildReadInspectionSizeCommand();
    QByteArray sizeResponse = requestData(sizeCmd, 60, 1000);

    int size = m_protocol->parseInspectionSize(sizeResponse);
    if (size <= 0) {
        Logger::logInfo("No Inspections data available");
        emit inspectionDatesReadFinished();
        return;
    }

    Logger::logInfo(QString("Inspections count: %1").arg(size));

    QByteArray cmd = m_protocol->buildReadInspectionCommand();
    QByteArray response = requestData(cmd, 60, 3000);

    if (response.isEmpty()) {
        Logger::logError("Received Inspection data is empty");
        return;
    }

    auto inspections = m_protocol->parseInspectionDateTime(response, m_storage->getLogsStartTime());

    for (const auto &[startSecs, endSecs] : inspections) {
        m_storage->addInspectionDateTime(startSecs, endSecs);
        Logger::logInfo(QString("Inspection: %1 - %2")
                            .arg(QDateTime::fromSecsSinceEpoch(startSecs).toString("dd.MM.yyyy hh:mm"))
                            .arg(QDateTime::fromSecsSinceEpoch(endSecs).toString("dd.MM.yyyy hh:mm")));
    }

    emit inspectionDatesReadFinished();
}

void SerialManager::writeInspectionDate()
{
    if (!m_protocol) return;

    auto inspectionDate = m_storage->getInspectionDateTimes();

    for(uint8_t i = 0; i < m_protocol->getInspectionEepromLength(); ++i){
        sendCommands(m_protocol->buildWriteInspectionCommand(i));
    }
    Logger::logWarning("Set new Inspection date from storage");
}

void SerialManager::readMeasureInterval()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildReadMeasureIntervalCommand();
    if(command.isEmpty()) {
        Logger::logInfo("Protocol doesn't support measure intervals");
        emit intervalReadFinished();
        return;
    }
    QByteArray response = requestData(command, 60, 1200);

    m_storage->setMeasureInterval(1);
    if (!response.isEmpty()) {
        int interval = static_cast<uint8_t>(response[0]);
        m_storage->setMeasureInterval(interval);
        emit intervalReadFinished();
    }
}

void SerialManager::readStartDelay()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildReadStartDelayCommand();
    if(command.isEmpty()) {
        Logger::logInfo("Protocol doesn't support start delays");
        return;
    }
    QByteArray response = requestData(command, 50, 1000);

    if (!response.isEmpty()) {
        int delay = static_cast<uint8_t>(response[0]);
        m_storage->setStartDelay(delay);
        emit startDelayReadFinished();
    }
}

void SerialManager::readDateTimeFromDevice()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildCommand(m_protocol->getReadDateTimeCommand(), 0, 0);
    QByteArray response = requestData(command, 70, 1800);

    if (response.size() >= 5) {
        QDateTime dt = m_protocol->decodeDateTime(response);
        m_storage->setDateTime(dt);
        Logger::logInfo(QString("Device date/time: %1").arg(dt.toString()));
        emit dateTimeReadFinished();
    }
}

void SerialManager::readFirmwareVersion()
{
    if (!m_protocol) return;

    QByteArray allData;
    for (int i = 0; i < m_protocol->getFirmwareEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadFirmwareCommand(i);
        QByteArray response = requestData(cmd, 60, 1000);
        allData.append(response);
    }

    if (!allData.isEmpty()) {
        QString version = m_protocol->parseFirmwareVersion(allData);
        m_storage->setFwVersion(version);
        emit firmwareVersionReadFinished(version);
    }
}

void SerialManager::readSerialNumber()
{
    if (!m_protocol) return;

    if (m_protocol->getSerialNumberEepromLength() == 0) {
        Logger::logInfo("Device has no serial number in EEPROM");
        return;
    }

    Logger::logInfo("Reading serial number...");

    QByteArray snBytes;

    for (int i = 0; i < m_protocol->getSerialNumberEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadSerialNumberCommand(i);
        QByteArray response = requestData(cmd, 80, 2000);
        if (response.isEmpty()) {
            Logger::logError(QString("Failed to read serial number byte %1").arg(i));
            return;
        }
        if(response.size() <= 1)
            snBytes.append(response.at(0));
        else
            snBytes.append(response);
    }

    Logger::logInfo(QString("SN bytes: %1").arg(QString(snBytes.toHex(' '))));

    QString sn = m_protocol->parseSerialNumber(snBytes);
    m_storage->setSn(sn);
    emit serialNumberReadFinished(sn);
    Logger::logInfo(QString("Serial number: %1").arg(sn));
}

void SerialManager::readTempHumid()
{
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildGetTempHumidCommand();
    QByteArray response = requestData(cmd, 100, 1200);
    if(!response.isEmpty()) {
        float tempIn = m_protocol->parseTemperatureHumidity(Sensors::TemperatureIn, response);
        float tempOut = m_protocol->parseTemperatureHumidity(Sensors::TemperatureOut, response);
        float humidIn = m_protocol->parseTemperatureHumidity(Sensors::HumidityIn, response);
        float humidOut = m_protocol->parseTemperatureHumidity(Sensors::HumidityOut, response);
        if(tempIn != 0)
            m_storage->setMeasurement(Sensors::TemperatureIn, tempIn);
        if(tempOut != 0)
            m_storage->setMeasurement(Sensors::TemperatureOut, tempOut);
        if(humidIn != 0)
            m_storage->setMeasurement(Sensors::HumidityIn, humidIn);
        if(humidOut != 0)
            m_storage->setMeasurement(Sensors::HumidityOut, humidOut);
    }
}

void SerialManager::readLogs()
{
    if (!m_protocol) return;
    emit logsReadStarted();
    QElapsedTimer timer;

    setHighBaudRate();

    timer.start();
    QByteArray response = requestData(m_protocol->buildReadLogsCommand(), 100, 10000);

    if (response.isEmpty()) {
        Logger::logWarning("Received empty log data");
        resetSpeed(); // don't leave the link stuck at 115200 on a failed download
        emit logsReadFinished();
        return;
    }

    response.append(';');

    QByteArray timestampData;
    for (int i = 0; i < m_protocol->getLogTimestampEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadLogTimestampCommand(i);
        QByteArray r = requestData(cmd, 70, 800);
        timestampData.append(r.isEmpty() ? QByteArray(1, 0) : r);
    }
    response.append(timestampData);

    // dumpLogsRaw(response);

    if(m_protocol->integratedControlRange()) {
        auto range1 = m_protocol->parseControlRange(Sensors::TemperatureIn, response);
        m_storage->setControlRange(Sensors::TemperatureIn, range1.first, range1.second);

        auto range2 = m_protocol->parseControlRange(Sensors::TemperatureOut, response);
        m_storage->setControlRange(Sensors::TemperatureOut, range2.first, range2.second);

        auto range3 = m_protocol->parseControlRange(Sensors::HumidityIn, response);
        m_storage->setControlRange(Sensors::HumidityIn, range3.first, range3.second);

        auto range4 = m_protocol->parseControlRange(Sensors::HumidityOut, response);
        m_storage->setControlRange(Sensors::HumidityOut, range4.first, range4.second);
    }

    int measureInterval = m_storage->getMeasureInterval();
    auto logs = m_protocol->parseLogs(response, m_storage->getMeasureInterval());

    for (int i = 1; i < logs.size(); i++) {
        qint64 gap = logs[i].timestamp - logs[i-1].timestamp;
        qint64 expectedGap = measureInterval * 60 * logs[i-1].amount;

        if (gap > expectedGap + measureInterval * 60) {
            Logger::logInfo(QString("Inspection found: gap=%1 sec, expected=%2 sec")
                                .arg(gap).arg(expectedGap));
            logs[i].isInspectionPoint = true;
        }
    }
    Logger::logInfo(QString("Parsed %1 log points").arg(logs.size()));

    qint64 elapsed = timer.elapsed();
    int bytes = logs.size() * sizeof(logs.first());
    float speed_kbps = (bytes * 8.0f) / (elapsed / 1000.0f) / 1000.0f;

    Logger::logInfo(QString("Block transfer: %1 bytes in %2 ms = %3 Kbps")
                        .arg(bytes).arg(elapsed).arg(speed_kbps, 0, 'f', 2));
    if (!logs.isEmpty()) {
        m_storage->setLogData(logs);
        emit logDataReady(logs);
    }

    resetSpeed(); // CRITICAL: without this a deadlock is possible

    emit logsReadFinished();
}

void SerialManager::readDeviceState()
{
    if (!m_protocol) return;

    QByteArray data_state = requestData(m_protocol->buildReadStateCommand());
    QByteArray data_prestate = requestData(m_protocol->buildReadPreStateCommand());

    Device::DeviceState prestate = static_cast<Device::DeviceState>(m_protocol->parseDevicePrevState(data_prestate));
    Device::DeviceState state = static_cast<Device::DeviceState>(m_protocol->parseDeviceState(data_state));
    m_storage->setDeviceState(state, prestate);

}

void SerialManager::resetSpeed()
{
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildResetBaudRateCommand();
    if(cmd.isEmpty()) {
        Logger::logInfo("Protocol doesn't support changing the baud rate");
        return;
    }
    QByteArray response = requestData(cmd, 100, 2000);
    if(response.isEmpty()) {
        Logger::logWarning("Couldn't reset baud rate: no response, forcing PC port back to 9600 anyway");
    } else if(m_protocol->parseResetBaudRateResponse(response)) {
        Logger::logInfo("Succesfully negotiated a speed reset");
    } else {
        Logger::logWarning("Couldn't reset baud rate to 9600: rejected, forcing PC port back to 9600 anyway");
    }

    // 9600 is the standard speed for everything except log transfer. Always resync the
    // PC side back to it, even if the device's acknowledgment was lost or malformed —
    // otherwise the QSerialPort object (created once in initComPort() and reused for
    // every future reconnect attempt) stays stuck at 115200 and every subsequent
    // handshake silently fails.
    m_serialPort->setBaudRate(9600);
    QThread::msleep(120);
}

void SerialManager::setHighBaudRate()
{
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildSetBaudRateCommand(115200);
    if(cmd.isEmpty()) {
        Logger::logInfo("Protocol doesn't support changing the baud rate");
        return;
    }

    m_serialPort->clear(QSerialPort::AllDirections);
    QByteArray response = requestData(cmd, 80, 600);
    if(response.isEmpty()) {
        Logger::logWarning("Couldn't negotiate a higher baud rate: no response");
        return;
    }

    if(m_protocol->parseBaudRateResponse(response)) {
        m_serialPort->setBaudRate(115200);
        Logger::logInfo("Baud rate changed on PC to 115200");

        QThread::msleep(120);

        m_serialPort->clear(QSerialPort::AllDirections);

        QByteArray testCmd = m_protocol->buildReadLogSizeCommand();
        QByteArray testResponse = requestData(testCmd, 100, 600);

        if(!testResponse.isEmpty()) {
            Logger::logInfo("Device confirmed working at 115200 baud rate");
        } else {
            Logger::logWarning("Device NOT responding at 115200, reverting to 9600");
            resetSpeed();
            return;
        }
    } else {
        Logger::logWarning("Couldn't negotiate a higher baud rate: rejected");
    }
}

void SerialManager::updateAllData()
{
    if (!m_serialPort || !m_serialPort->isOpen()) return;

    readDeviceState();
    emit readingStarted();
    readTimezone();
    readDateTimeFromDevice();
    readMeasureInterval();
    readStartDelay();
    readControlRange();
    readSerialNumber();
    readFirmwareVersion();
    readInspectionDate();
    readTempHumid();
    readLogs();
    readDeviceState();

    emit readingFinished();
}

void SerialManager::delay(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}