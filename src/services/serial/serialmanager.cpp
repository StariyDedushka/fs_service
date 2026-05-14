// serialmanager.cpp
#include "serialmanager.h"

SerialManager::SerialManager(UnifiedInfoStorage *storage, QObject *parent)
    : m_serialPort(nullptr)
    , m_storage(storage)
{
}

SerialManager::~SerialManager()
{
    closeSerialPort();
    delete m_serialPort;
}

void SerialManager::dumpLogsRaw(const QByteArray& raw) {
    Logger::logInfo("=== RAW LOG BYTES ===");
    QString hex;
    for (int i = 0; i < qMin(100, raw.size()); ++i) {
        hex += QString("%1 ").arg((quint8)raw[i], 2, 16, QChar('0'));
        if ((i + 1) % 16 == 0) {
            Logger::logInfo(hex);
            hex.clear();
        }
    }
    if (!hex.isEmpty()) Logger::logInfo(hex);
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
        m_serialPort->clear(QSerialPort::AllDirections);
        m_serialPort->close();
        emit deviceDisconnected(m_protocol ? m_protocol->type() : QString());
    }
}

bool SerialManager::identifyDevice()
{
    if (!m_serialPort->isOpen() || !m_protocol) return false;

    QByteArray command = m_protocol->buildCommand(m_protocol->getHandshakeCommand(), 0x00, 0x00);
    QByteArray response = requestData(command, 200, 3000);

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

    // if (m_protocol->type() == "si3k") {
    //     // SI3K: один диапазон температуры
    //     auto [lower, upper] = m_protocol->parseControlRange(Sensors::TemperatureIn, buf);

    //     m_storage->setControlRange(Sensors::TemperatureIn, lower, upper);
    //     m_storage->setControlStatus(true);
    //     emit controlRangeReadFinished(Sensors::TemperatureIn, lower, upper);

    //     Logger::logInfo(QString("SI3K control range: %1..%2").arg(lower).arg(upper));
    // }
    // else if (m_protocol->type() == "102") {
    //     // 102: парсим флаги отдельно для температуры и влажности

    //     // Диапазон температуры
    //     auto [tempLower, tempUpper] = m_protocol->parseControlRange(Sensors::TemperatureIn, buf);
    //     m_storage->setControlRange(Sensors::TemperatureIn, tempLower, tempUpper);
    //     emit controlRangeReadFinished(Sensors::TemperatureIn, tempLower, tempUpper);

    //     // Диапазон влажности
    //     auto [humidLower, humidUpper] = m_protocol->parseControlRange(Sensors::HumidityOut, buf);
    //     m_storage->setControlRange(Sensors::HumidityIn, humidLower, humidUpper);
    //     emit controlRangeReadFinished(Sensors::HumidityIn, humidLower, humidUpper);
    //     if(tempLower == 0
    //         && tempUpper == 0
    //         && humidLower == 0
    //         && humidUpper == 0)
    //         m_storage->setControlStatus(false);
    //     else
    //         m_storage->setControlStatus(true);

    //     Logger::logInfo(QString("102 control ranges - Temp: %1..%2, Humidity: %3..%4")
    //                         .arg(tempLower).arg(tempUpper)
    //                         .arg(humidLower).arg(humidUpper));
    // }
    // else if (m_protocol->type() == "212") {
    //     // 212: 4 диапазона (внутренняя/внешняя температура, внутренняя/внешняя влажность)

    //     auto [inTempLower, inTempUpper] = m_protocol->parseControlRange(Sensors::TemperatureIn, buf);
    //     m_storage->setControlRange(Sensors::TemperatureIn, inTempLower, inTempUpper);
    //     emit controlRangeReadFinished(Sensors::TemperatureIn, inTempLower, inTempUpper);

    //     auto [outTempLower, outTempUpper] = m_protocol->parseControlRange(Sensors::TemperatureOut, buf);
    //     m_storage->setControlRange(Sensors::TemperatureOut, outTempLower, outTempUpper);
    //     emit controlRangeReadFinished(Sensors::TemperatureOut, outTempLower, outTempUpper);

    //     auto [inHumidLower, inHumidUpper] = m_protocol->parseControlRange(Sensors::HumidityIn, buf);
    //     m_storage->setControlRange(Sensors::HumidityIn, inHumidLower, inHumidUpper);
    //     emit controlRangeReadFinished(Sensors::HumidityIn, inHumidLower, inHumidUpper);

    //     auto [outHumidLower, outHumidUpper] = m_protocol->parseControlRange(Sensors::HumidityOut, buf);
    //     m_storage->setControlRange(Sensors::HumidityOut, outHumidLower, outHumidUpper);
    //     emit controlRangeReadFinished(Sensors::HumidityOut, outHumidLower, outHumidUpper);

    //     Logger::logInfo(QString("212 control ranges - InTemp: %1..%2, OutTemp: %3..%4, InHum: %5..%6, OutHum: %7..%8")
    //                         .arg(inTempLower).arg(inTempUpper)
    //                         .arg(outTempLower).arg(outTempUpper)
    //                         .arg(inHumidLower).arg(inHumidUpper)
    //                         .arg(outHumidLower).arg(outHumidUpper));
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

    QByteArray command = m_protocol->buildReadEepromCommand(m_protocol->getMeasureIntervalEeprom());
    QByteArray response = requestData(command, 100, 2000);
    if(m_protocol->type() == "212") {
        m_storage->setMeasureInterval(1);
        emit intervalReadFinished();
        return;
    }

    if (!response.isEmpty()) {
        int interval = static_cast<uint8_t>(response[0]);
        m_storage->setMeasureInterval(interval);
        emit intervalReadFinished();
    }
}

void SerialManager::readStartDelay()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildReadEepromCommand(m_protocol->getStartDelayEeprom());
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

void SerialManager::readLogs()
{
    if (!m_protocol) return;
    emit logsReadStarted();

    // Читаем основные данные логов
    QByteArray response = requestData(
        m_protocol->buildReadLogsCommand(), 100, 30000);

    if (response.isEmpty()) {
        Logger::logWarning("Received empty log data");
        emit logsReadFinished();
        return;
    }

    // Добавляем разделитель
    response.append(';');

    // // Читаем временные метки начала и конца логов
    // const uint8_t tsBase = m_protocol->getLogTimestampEepromStart();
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

    if (!logs.isEmpty()) {
        m_storage->setLogData(logs);
    }

    emit logsReadFinished();
}

void SerialManager::updateAllData()
{
    if (!m_serialPort->isOpen()) return;

    readTimezone();
    readDateTimeFromDevice();
    readMeasureInterval();
    readStartDelay();
    readControlRanges();
    readSerialNumber();
    readFirmwareVersion();
    readVerificationDate();
    readLogs();

    emit readingFinished();
}

void SerialManager::delay(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}
