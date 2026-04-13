// serialmanager.cpp
#include "serialmanager.h"
#include "abstractserialprotocol.h"
#include "abstractinfostorage.h"
#include <QSerialPortInfo>
#include <QDeadlineTimer>
#include <QtEndian>

SerialManager::SerialManager(AbstractInfoStorage *storage, QObject *parent)
    : AbstractSerialManager(parent)
    , m_serialPort(new QSerialPort())
    , m_storage(storage)
{
    initComPort();
    // connect(m_serialPort, &QSerialPort::readyRead, this, &SerialManager::handleReadyRead);
    connect(m_serialPort, &QSerialPort::errorOccurred, this, &SerialManager::handlePortError);
}

SerialManager::~SerialManager()
{
    closeSerialPort();
    delete m_serialPort;
}

void SerialManager::setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol)
{
    m_protocol = std::move(protocol);
    if (m_protocol) {
        Logger::logInfo(QString("Protocol set: %1").arg(m_protocol->protocolType()).toStdString());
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
    m_serialPort->setBaudRate(QSerialPort::Baud9600);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::TwoStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);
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
        Logger::logInfo(QString("Device identified: %1").arg(deviceType).toStdString());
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

    // Очищаем буфер перед отправкой
    // m_serialPort->clear(QSerialPort::Input);

    // Отправляем команду
    qint64 written = m_serialPort->write(command);
    if (written != command.size()) {
        Logger::logWarning(QString("Write failed: wrote %1 of %2 bytes")
                               .arg(written).arg(command.size()).toStdString());
    }

    if (!m_serialPort->waitForBytesWritten(500)) {
        Logger::logWarning("Bytes written timeout");
    }

    Logger::logInfo(QString("Command sent. Waiting (global: %1ms, inter-packet: %2ms)")
                        .arg(globalTimeoutMs).arg(interPacketTimeoutMs).toStdString());

    QByteArray result;
    QDeadlineTimer deadline(globalTimeoutMs);

    // Ждём первый байт
    int firstByteTimeout = qMin(globalTimeoutMs, (int)deadline.remainingTime());
    if (!m_serialPort->waitForReadyRead(firstByteTimeout)) {
        Logger::logWarning("No response received (global timeout)");
        return {};
    }

    // Читаем пока данные поступают
    while (!deadline.hasExpired()) {
        result.append(m_serialPort->readAll());

        int remaining = (int)deadline.remainingTime();
        int waitMs = qMin(interPacketTimeoutMs, remaining);

        if (!m_serialPort->waitForReadyRead(waitMs)) {
            break;
        }
    }

    if (m_serialPort->bytesAvailable() > 0) {
        result.append(m_serialPort->readAll());
    }

    if (result.isEmpty()) {
        Logger::logWarning("No response received");
    } else {
        Logger::logInfo(QString("Response received: %1 bytes").arg(result.size()).toStdString());
        Logger::logInfo(QString("Response contents: ").append(result.toStdString()).toStdString());
    }

    return result;
}

void SerialManager::sendCommand(const QByteArray &command)
{
    if (m_serialPort->isOpen()) {
        m_serialPort->write(command);
        m_serialPort->waitForBytesWritten(500);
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

    if (m_protocol->getApplyDateTimeCommand() != 0) {
        delay(100);
    }
}

void SerialManager::writeControlRange()
{
    if (!m_protocol) return;

    int lower = m_storage->getControlRangeLower("temperature");
    int upper = m_storage->getControlRangeUpper("temperature");

    QByteArray commands = m_protocol->buildControlRangeCommands(lower, upper);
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
        m_protocol->getMeasureIntervalEeprom(),
        static_cast<uint8_t>(m_storage->getMeasureInterval()));
    sendCommand(command);
}

void SerialManager::writeStartDelay()
{
    if (!m_protocol) return;

    QByteArray command = m_protocol->buildWriteEepromCommand(
        m_protocol->getStartDelayEeprom(),
        static_cast<uint8_t>(m_storage->getStartDelay()));
    sendCommand(command);
}

void SerialManager::writeAllSettings()
{
    writeDateTime();
    writeControlRange();
    writeMeasureInterval();
    writeStartDelay();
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
        Logger::logInfo(QString("Device date/time: %1").arg(dt.toString()).toStdString());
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
        // 1xx не имеет serial number в EEPROM
        return;
    }

    QByteArray allData;
    for (int i = 0; i < m_protocol->getSerialNumberEepromLength(); ++i) {
        QByteArray cmd = m_protocol->buildReadEepromCommand(
            m_protocol->getSerialNumberEepromStart() + i);
        QByteArray response = sendCommandAndWait(cmd, 100, 2000);
        allData.append(response);
    }

    if (!allData.isEmpty()) {
        QString sn = m_protocol->parseSerialNumber(allData);
        m_storage->setSn(sn);
        emit serialNumberReadFinished(sn);
    }
}

void SerialManager::readLogs()
{
    if (!m_protocol) return;

    emit logsReadStarted();

    QByteArray command = m_protocol->buildReadLogsCommand();
    QByteArray response = sendCommandAndWait(command, 100, 30000);

    if (!response.isEmpty()) {
        QVector<Data::LogPoint> logs = m_protocol->parseLogs(response);
        m_storage->setLogData(logs);
        emit logDataReady(logs);
    }

    emit logsReadFinished();
}

void SerialManager::updateAllData()
{
    if (!m_serialPort->isOpen()) return;

    readSerialNumber();
    readFirmwareVersion();
    readDateTimeFromDevice();
    readMeasureInterval();
    readStartDelay();

    emit readingFinished();
}

void SerialManager::delay(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}