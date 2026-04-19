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
        Logger::logInfo(QString("Protocol set: %1").arg(m_protocol->protocolType()));
    }
}

QString SerialManager::protocolType() const
{
    return m_protocol ? m_protocol->protocolType() : QString();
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
    // Проверяем, что мы в правильном потоке
    if (thread() != QThread::currentThread()) {
        qWarning() << "initComPort called from wrong thread! Current:" << QThread::currentThread()
        << "Expected:" << thread();
        // Переносим вызов в правильный поток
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
                emit deviceFound(m_protocol->protocolType());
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
        emit deviceDisconnected(m_protocol ? m_protocol->protocolType() : QString());
    }
}

bool SerialManager::identifyDevice()
{
    if (!m_serialPort->isOpen() || !m_protocol) return false;

    // Формируем команду handshake через протокол
    QByteArray command = m_protocol->buildCommand(m_protocol->getHandshakeCommand(), 0x00, 0x00);
    QByteArray response = sendCommandAndWait(command, 200, 3000);

    if (m_protocol->isValidHandshakeResponse(response)) {
        QString deviceType = m_protocol->parseDeviceType(response);
        m_storage->setModelDevice(deviceType);
        Logger::logInfo(QString("Device identified: %1").arg(deviceType));
        return true;
    }

    Logger::logWarning("Handshake failed");
    return false;
}

// ПРАВИЛЬНЫЙ sendCommandAndWait (как в SerialSi3kManager)
QByteArray SerialManager::sendCommandAndWait(const QByteArray &command,
                                             int interPacketTimeoutMs,
                                             int globalTimeoutMs)
{
    if (!m_serialPort->isOpen()) {
        Logger::logError("sendCommandAndWait: port is not open");
        return {};
    }

    // КРИТИЧЕСКИ ВАЖНО: очищаем входной буфер перед отправкой
    m_serialPort->clear(QSerialPort::Input);

    // Отправляем команду
    qint64 written = m_serialPort->write(command);
    if (written != command.size()) {
        Logger::logWarning(QString("Write failed: wrote %1 of %2 bytes")
                               .arg(written).arg(command.size()));
    }

    if (!m_serialPort->waitForBytesWritten(500)) {
        Logger::logWarning("Bytes written timeout");
    }

    // Даём устройству время на подготовку ответа
    QThread::msleep(20);

    QByteArray result;
    QDeadlineTimer deadline(globalTimeoutMs);

    // Ждём первый байт с правильным таймаутом
    if (!m_serialPort->waitForReadyRead(globalTimeoutMs)) {
        Logger::logWarning("No response received");
        return {};
    }

    // Читаем ровно столько, сколько нужно для этой команды
    // Для EEPROM команд это 1 байт, но мы не знаем заранее
    // Поэтому читаем с таймаутом между пакетами
    while (!deadline.hasExpired()) {
        result.append(m_serialPort->readAll());

        // Если после паузы нет новых данных - выходим
        if (!m_serialPort->waitForReadyRead(interPacketTimeoutMs)) {
            break;
        }
    }

    // Logger::logInfo(QString("Response: %1 bytes").arg(result.size()));
    return result;
}

void SerialManager::sendCommand(const QByteArray &command)
{
    if (m_serialPort->isOpen()) {
        m_serialPort->write(command);
        m_serialPort->waitForBytesWritten(500);
        QThread::msleep(70);
    }
}

void SerialManager::handleReadyRead()
{
    // Обработка готовности чтения - сигнал для других методов
}

void SerialManager::handlePortError(QSerialPort::SerialPortError error)
{
    Q_UNUSED(error)
}

void SerialManager::writeDateTime()
{
    if (!m_protocol) return;

    QByteArray commands = m_protocol->buildSetDateTimeCommands(m_storage->getDateTime());
    sendCommand(commands);

    // if (m_protocol->getApplyDateTimeCommand() != 0) {
    //     delay(100);
    // }
}

void SerialManager::writeControlRange()
{
    if (!m_protocol) return;

    int lower = m_storage->getControlRangeLower("temperature");
    int upper = m_storage->getControlRangeUpper("temperature");

    QByteArray commands = m_protocol->buildControlRangeCommands(lower, upper);
    Logger::logInfo(QString("Writing control range: %1, %2").arg(lower).arg(upper));
    sendCommand(commands);
}

void SerialManager::writeAcceptableViolationTime()
{
    // Реализация при необходимости
}

void SerialManager::writeMeasureInterval()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildWriteEepromCommand(
        static_cast<uint8_t>(m_storage->getMeasureInterval()),
        m_protocol->getMeasureIntervalEeprom());
    sendCommand(command);
}

void SerialManager::writeStartDelay()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildWriteEepromCommand(
        static_cast<uint8_t>(m_storage->getStartDelay()),
        m_protocol->getStartDelayEeprom());
    sendCommand(command);
    Logger::logInfo(QString("Writing start delay: %1").arg(m_storage->getStartDelay()));
}

void SerialManager::writeAllSettings()
{
    writeDateTime();
    writeControlRange();
    writeMeasureInterval();
    writeStartDelay();
}

void SerialManager::readControlRange()
{
    if (!m_protocol) return;

    constexpr int RANGE_COUNT = 6;
    constexpr int BYTES_PER_RANGE = 2;
    constexpr int TOTAL_BYTES = RANGE_COUNT * BYTES_PER_RANGE;

    QByteArray buf;
    buf.reserve(TOTAL_BYTES);

    const uint8_t baseAddr = m_protocol->getControlRangeEepromStart();

    for (int i = 0; i < TOTAL_BYTES; i++) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(baseAddr + i);
        QByteArray response = sendCommandAndWait(cmd, 80, 6000);

        if (response.isEmpty()) {
            Logger::logError(QString("Failed to read temperature range byte %1").arg(i));
            return;
        }
        buf.append(response);
    }

    int lowerLimit = 0;
    int upperLimit = 0;

    for (int i = 0; i < RANGE_COUNT; i++) {
        qint16 value = static_cast<qint16>((static_cast<quint8>(buf[i * 2]) << 8) |
                                           static_cast<quint8>(buf[i * 2 + 1]));
        if (i == 1) lowerLimit = value / 10;
        if (i == 2) upperLimit = value / 10;
    }

    Logger::logInfo(QString("Control range read successful: lower %1; upper %2").arg(lowerLimit).arg(upperLimit));
    m_storage->setControlRange("temperature", lowerLimit, upperLimit);
    emit controlRangeReadFinished("temperature", lowerLimit, upperLimit);
}

void SerialManager::readTimezone()
{
    if (!m_protocol) return;

    if (m_protocol->getTimezoneEepromLength() == 0) {
        Logger::logInfo("Protocol doesn't support timezone");
        return;
    }

    QByteArray allData;
    for (int i = 0; i < m_protocol->getTimezoneEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(
            m_protocol->getTimezoneEepromStart() + i);
        QByteArray response = sendCommandAndWait(cmd, 100, 2000);
        allData.append(response);
    }

    if (!allData.isEmpty()) {
        int tz = m_protocol->parseTimezone(allData);
        m_storage->setTimezone(tz);
        emit timezoneReadFinished();
    }
}

void SerialManager::readInspections()
{
    if (!m_protocol) return;

    QByteArray sizeCmd = m_protocol->buildReadInspectionsSizeCommand();
    QByteArray sizeResponse = sendCommandAndWait(sizeCmd, 100, 2000);

    int size = m_protocol->parseInspectionsSize(sizeResponse);
    if (size <= 0) {
        Logger::logInfo("No inspections data available");
        emit inspectionsReadFinished();
        return;
    }

    QByteArray cmd = m_protocol->buildReadInspectionsCommand();
    QByteArray response = sendCommandAndWait(cmd, 100, 5000);

    // TODO: Parse inspections data

    emit inspectionsReadFinished();
}

void SerialManager::readMeasureInterval()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildReadEepromCommand(m_protocol->getMeasureIntervalEeprom());
    QByteArray response = sendCommandAndWait(command, 100, 2000);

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
    QByteArray response = sendCommandAndWait(command, 100, 2000);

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
    QByteArray response = sendCommandAndWait(command, 100, 3000);

    if (response.size() >= 5) {
        QDateTime dt = m_protocol->decodeDateTime(response);
        m_storage->setDateTime(dt);
        Logger::logInfo(QString("Device date/time: %1").arg(dt.toString()));
    }
}

void SerialManager::readFirmwareVersion()
{
    if (!m_protocol) return;

    QByteArray allData;
    for (int i = 0; i < m_protocol->getFirmwareEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(
            m_protocol->getFirmwareEepromStart() + i);
        QByteArray response = sendCommandAndWait(cmd, 100, 2000);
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
    snBytes.resize(4);
    for (int i = 0; i < 4; i++) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(
            m_protocol->getSerialNumberEepromStart() + i);
        QByteArray response = sendCommandAndWait(cmd, 100, 2000);
        if (response.isEmpty()) {
            Logger::logError(QString("Failed to read serial number byte ").arg(i));
            return;
        }
        // КЛЮЧЕВО: обратный порядок! [3 - i]
        snBytes[3 - i] = response[0];
    }

    quint32 snNum = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar*>(snBytes.constData()));
    QString sn = QString::number(snNum);

    m_storage->setSn(sn);
    emit serialNumberReadFinished(sn);
    Logger::logInfo(QString("Serial number: %1").arg(sn));
}

void SerialManager::readLogs()
{
    if (!m_protocol) return;
    emit logsReadStarted();

    QByteArray response = sendCommandAndWait(
        m_protocol->buildReadLogsCommand(), 100, 30000);
    response.append(';');

    const uint8_t tsBase = m_protocol->getLogTimestampEepromStart();
    for (int i = 0; i < m_protocol->getLogTimestampEepromLength(); ++i) {
        QByteArray r = sendCommandAndWait(
            m_protocol->buildReadEepromCommand(tsBase + i), 70, 2000);
        response.append(r.isEmpty() ? QByteArray(1, 0) : r);
    }

    if (!response.isEmpty()) {
        dumpLogsRaw(response);
        QVector<Data::LogPoint> logs =
            m_protocol->parseLogs(response, m_storage->getMeasureInterval());
        Logger::logInfo(QString("Parsed %1 log points").arg(logs.size()));

        if (!logs.isEmpty()) {
            m_storage->setLogData(logs);
        }
    }

    emit logsReadFinished();
}

void SerialManager::updateAllData()
{
    if (!m_serialPort->isOpen()) return;

    readTimezone();        // 1. Сначала timezone
    readMeasureInterval(); // 2. Интервал измерения
    readStartDelay();      // 3. Задержка старта
    readControlRange();    // 4. Диапазоны температур
    readSerialNumber();    // 5. Серийный номер
    readFirmwareVersion(); // 6. Версия прошивки
    readInspections();     // 7. Инспекции
    readLogs();

    emit readingFinished();
}

void SerialManager::delay(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

