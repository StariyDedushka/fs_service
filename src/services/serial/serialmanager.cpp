// serialmanager.cpp
#include "serialmanager.h"

SerialManager::SerialManager(UnifiedInfoStorage *storage, QObject *parent)
    : m_serialPort(nullptr)
    , m_storage(storage)
{
    connect(this, &SerialManager::deviceFound, this, &SerialManager::setupPollTimer);
}

SerialManager::~SerialManager()
{
    closeSerialPort();
    delete m_serialPort;
    delete m_pollTimer;
}

void SerialManager::setupPollTimer(const QString& name) {
    Q_UNUSED(name)
    m_pollTimer = new QTimer();
    m_pollTimer->setInterval(15 * 1000);
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readTempHumid);
    connect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readDateTimeFromDevice);
    connect(this, &SerialManager::deviceDisconnected, this, &SerialManager::stopPollTimer);
    m_pollTimer->start();
}

void SerialManager::stopPollTimer(const QString& name) {
    Q_UNUSED(name)
    if(!m_pollTimer) return;
    m_pollTimer->stop();
    disconnect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readTempHumid);
    disconnect(m_pollTimer, &QTimer::timeout, this, &SerialManager::readDateTimeFromDevice);
    delete m_pollTimer;
}

void SerialManager::dumpLogsRaw(const QByteArray& raw) {
    QFile file("logs_dump.bin");
    if(!file.open(QIODevice::WriteOnly)) {
        Logger::logWarning("Couldn't open the file for the raw log dump");
        return;
    }
    file.write(raw);
    file.close();
    // QString hex;
    // for (int i = 0; i < qMin(1200, raw.size()); ++i) {
    //     hex += QString("%1 ").arg((quint8)raw[i], 2, 16, QChar('0'));
    //     if ((i + 1) % 16 == 0) {
    //         Logger::logInfo(hex);
    //         hex.clear();
    //     }
    // }
    // if (!hex.isEmpty()) Logger::logInfo(hex);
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
    QString port = m_serialPort->portName();
    QString numberPort;
    for (int i = 3; i < port.size(); ++i) {
        numberPort += port[i];
    }
    return numberPort.toUInt();
}

void SerialManager::initComPort()
{
    if (thread() != QThread::currentThread()) {
        qWarning() << "initComPort called from wrong thread! Current:" << QThread::currentThread()
        << "Expected:" << thread();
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
                emit deviceFound(m_protocol->type());
                emit connected();
                return true;
            }
            m_serialPort->close();
        }
    }
    emit failedToConnect();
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
    if (m_serialPort->isOpen()) {
        resetSpeed();
        m_serialPort->clear(QSerialPort::AllDirections);
        m_serialPort->close();
        emit deviceDisconnected(m_protocol ? m_protocol->type() : QString());
    }
}

bool SerialManager::identifyDevice()
{
    if (!m_serialPort->isOpen() || !m_protocol) return false;

    QByteArray command = m_protocol->buildCommand(m_protocol->getHandshakeCommand(), 0x00, 0x00);
    QByteArray response = requestData(command, 50, 1000);

    if (m_protocol->isValidHandshakeResponse(response)) {
        QString deviceType = m_protocol->parseDeviceType(response);
        m_storage->setModelDevice(deviceType);
        Logger::logInfo(QString("Device identified: %1").arg(deviceType));
        return true;
    }

    Logger::logWarning("Handshake failed");
    return false;
}

QByteArray SerialManager::requestData(const QByteArray &command,
                                      int interPacketTimeoutMs,
                                      int globalTimeoutMs)
{
    if (!m_serialPort->isOpen()) {
        Logger::logError("requestData: port is not open");
        return {};
    }

    m_serialPort->clear(QSerialPort::Input);

    qint64 written = m_serialPort->write(command);
    if (written != command.size()) {
        Logger::logWarning(QString("Write failed: wrote %1 of %2 bytes")
                               .arg(written).arg(command.size()));
    }

    if (!m_serialPort->waitForBytesWritten(500)) {
        Logger::logWarning("Bytes written timeout");
    }

    QThread::msleep(40);

    QByteArray result;
    QDeadlineTimer deadline(globalTimeoutMs);

    if (!m_serialPort->waitForReadyRead(globalTimeoutMs)) {
        Logger::logWarning("No response received");
        return {};
    }

    while (!deadline.hasExpired()) {
        result.append(m_serialPort->readAll());

        if (!m_serialPort->waitForReadyRead(interPacketTimeoutMs)) {
            break;
        }
    }

    return result;
}

QList<QByteArray> SerialManager::splitCommands(const QByteArray& commands) {
    QList<QByteArray> commandList;
    int start = 0;
    while (start < commands.size()) {
        int next = commands.indexOf(0xF0, start + 1);
        if (next == -1) {
            commandList.append(commands.mid(start));
            break;
        }
        commandList.append(commands.mid(start, next - start));
        start = next;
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
    Q_UNUSED(error)
}

void SerialManager::writeDateTime()
{
    if (!m_protocol) return;

    QByteArray commands = m_protocol->buildSetDateTimeCommands(m_storage->getDateTime());
    sendCommands(commands);
}

// serialmanager.cpp:
void SerialManager::writeControlRange()
{
    if (!m_protocol) return;

    // Собираем диапазоны из хранилища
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

    // Вызываем единый метод, протокол сам решит как обработать
    QByteArray commands = m_protocol->buildWriteControlSettingsCommand(ranges);
    sendCommands(commands);

    Logger::logInfo("Control settings written successfully");
}

void SerialManager::writeAcceptableViolationTime()
{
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
    writeVerificationDate();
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

    const uint8_t length = m_protocol->getControlRangeEepromLength();

    QByteArray buf;
    for (int i = 0; i < length; ++i) {
        QByteArray cmd = m_protocol->buildControlRangeReadCommand(i);
        QByteArray response = requestData(cmd, 80, 6000);
        if (response.isEmpty()) {
            Logger::logError(QString("Failed to read control range byte %1").arg(i));
            return;
        }
        buf.append(response);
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
            auto [lower, upper] = m_protocol->parseControlRange(type, buf);
            m_storage->setControlRange(type, lower, upper);
            m_storage->setControlStatus(true);
            if(lower == 0 && upper == 0)
                counter++;
            emit controlRangeReadFinished(type, lower, upper);
        }
    }
    // if all ranges are zero, control ranges are not active in the device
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
        QByteArray cmd = m_protocol->buildReadEepromCommand(
            m_protocol->getTimezoneEepromStart() + i);
        QByteArray response = requestData(cmd, 100, 2000);
        allData.append(response);
    }

    if (!allData.isEmpty()) {
        int tz = m_protocol->parseTimezone(allData);
        m_storage->setTimezone(tz);
        emit timezoneReadFinished();
    }
}

void SerialManager::readVerificationDate()
{
    if (!m_protocol) return;

    // Читаем количество инспекций
    QByteArray sizeCmd = m_protocol->buildReadVerificationSizeCommand();
    QByteArray sizeResponse = requestData(sizeCmd, 100, 2000);

    int size = m_protocol->parseVerificationSize(sizeResponse);
    if (size <= 0) {
        Logger::logInfo("No verifications data available");
        emit verificationDateReadFinished();
        return;
    }

    Logger::logInfo(QString("Verifications count: %1").arg(size));

    // Читаем все инспекции одной командой
    QByteArray cmd = m_protocol->buildReadVerificationCommand();
    QByteArray response = requestData(cmd, 100, 3000);

    if (response.isEmpty()) {
        Logger::logError("Received verification data is empty");
        return;
    }

    // Парсим через протокол
    QDate verificationDate = m_protocol->parseVerificationDate(response);

    if(verificationDate.isNull() || !verificationDate.isValid()) {
        Logger::logError("Received verification data is not valid");
        return;
    }

    Logger::logInfo("Parsed verification date: " + verificationDate.toString("dd.MM.yyyy"));
    m_storage->setVerificationDate(verificationDate);
    emit verificationDateReadFinished();
}

void SerialManager::writeVerificationDate() {
    QDate verificationDate = m_storage->getVerificationDate();

    uint8_t date[4];
    date[0] = static_cast<uint8_t>(verificationDate.year() / 100);
    date[1] = static_cast<uint8_t>((verificationDate.year() % 100) & 0xFF);
    date[2] = static_cast<uint8_t>((verificationDate.month() % 100) & 0xFF);
    date[3] = static_cast<uint8_t>((verificationDate.day() % 100) & 0xFF);

    for(uint8_t i = 0; i < m_protocol->getVerificationEepromLength(); ++i){
        sendCommands(m_protocol->buildWriteVerificationCommand(i));
    }
    m_storage->setVerificationDate(verificationDate);
    Logger::logWarning("Set new verification date from storage");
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
    QByteArray response = requestData(command, 100, 2000);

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
    QByteArray response = requestData(command, 100, 2000);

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
    QByteArray response = requestData(command, 100, 3000);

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
        QByteArray response = requestData(cmd, 100, 2000);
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
        QByteArray response = requestData(cmd, 200, 5000);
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

void SerialManager::readTempHumid() {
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

    // the logs can get really big, a higher baud rate is noticeable
    setHighBaudRate();

    timer.start();
    // Читаем основные данные логов
    QByteArray response = requestData(
        m_protocol->buildReadLogsCommand(), 100, 20000);

    if (response.isEmpty()) {
        Logger::logWarning("Received empty log data");
        emit logsReadFinished();
        return;
    }

    // Добавляем разделитель
    response.append(';');

    // Reading timestamps for log start/end
    // if the protocol specifies a zero timestamp sector length we continue
    QByteArray timestampData;
    for (int i = 0; i < m_protocol->getLogTimestampEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadLogTimestampCommand(i);
        QByteArray r = requestData(cmd, 70, 2000);
        timestampData.append(r.isEmpty() ? QByteArray(1, 0) : r);
    }
    response.append(timestampData);

    dumpLogsRaw(response);

    QVector<Data::LogPoint> logs =
        m_protocol->parseLogs(response, m_storage->getMeasureInterval());

    Logger::logInfo(QString("Parsed %1 log points").arg(logs.size()));

    qint64 elapsed = timer.elapsed();
    int bytes = logs.size() * 31; // 31 bytes is the size of the Data::LogPoint struct
    float speed_mbps = (bytes * 8.0f) / (elapsed / 1000.0f) / 1000000.0f;

    Logger::logInfo(QString("Block transfer: %1 bytes in %2 ms = %3 Mbps")
                        .arg(bytes).arg(elapsed).arg(speed_mbps, 0, 'f', 2));
    if (!logs.isEmpty()) {
        m_storage->setLogData(logs);
    }
    resetSpeed();

    emit logsReadFinished();
}

void SerialManager::readDeviceState() {
    QByteArray data = requestData(m_protocol->buildReadStateCommand());

}

void SerialManager::resetSpeed() {
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildSetBaudRateCommand(9600);
    if(cmd.isEmpty()) {
        Logger::logInfo("Protocol doesn't support changing the baud rate");
        return;
    }
    QByteArray response = requestData(cmd, 100, 3000);
    if(response.isEmpty()) {
        Logger::logWarning("Couldn't reset baud rate: no response");
        return;
    }
    if(m_protocol->parseBaudRateResponse(response)) {
        Logger::logInfo("Succesfully negotiated a speed reset");
        m_serialPort->setBaudRate(9600);
    } else
        Logger::logWarning("Couldn't reset baud rate to 9600: rejected");
}

void SerialManager::setHighBaudRate() {
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildSetBaudRateCommand(115200);
    if(cmd.isEmpty()) {
        Logger::logInfo("Protocol doesn't support changing the baud rate");
        return;
    }

    // 1. Отправляем команду на 9600
    QByteArray response = requestData(cmd, 100, 3000);
    if(response.isEmpty()) {
        Logger::logWarning("Couldn't negotiate a higher baud rate: no response");
        return;
    }

    if(m_protocol->parseBaudRateResponse(response)) {
        // 2. Меняем скорость на ПК
        m_serialPort->setBaudRate(115200);
        Logger::logInfo("Baud rate changed on PC to 115200");

        // 3. ВАЖНО: даём устройству время переключиться
        QThread::msleep(200);

        // 4. Чистим буферы от возможного мусора
        m_serialPort->clear(QSerialPort::AllDirections);

        // 5. ВЕРИФИКАЦИЯ: отправляем простую команду (например, идентификацию)
        QByteArray testCmd = m_protocol->buildReadLogSizeCommand();
        QByteArray testResponse = requestData(testCmd, 100, 1000);

        if(!testResponse.isEmpty()) {
            Logger::logInfo("Device confirmed working at 115200 baud rate");
        } else {
            Logger::logWarning("Device NOT responding at 115200, reverting to 9600");
            resetSpeed(); // Откатываемся
            return;
        }
    } else {
        Logger::logWarning("Couldn't negotiate a higher baud rate: rejected");
    }
}

void SerialManager::updateAllData()
{
    if (!m_serialPort->isOpen()) return;

    emit readingStarted();
    readTimezone();
    readDateTimeFromDevice();
    readMeasureInterval();
    readStartDelay();
    readControlRanges();
    readSerialNumber();
    readFirmwareVersion();
    readVerificationDate();
    readTempHumid();
    readLogs();

    emit readingFinished();
}

void SerialManager::delay(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}
