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

    // Формируем команду handshake через протокол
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

    // Читаем до тех пор, пока интервал между входящими данными не станет слишком большим,
    // т.е. пока все данные по команде не придут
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

QList<QByteArray> SerialManager::splitCommands(const QByteArray& commands) {
    QList<QByteArray> commandList;
    int start = 0;
    while (start < commands.size()) {
        // Ищем начало следующей команды (0xF0)
        int next = commands.indexOf(0xF0, start + 1);
        if (next == -1) {
            // Если это последняя команда или данные без маркера в конце
            commandList.append(commands.mid(start));
            break;
        }
        // Извлекаем команду вместе с начальным 0xF0
        commandList.append(commands.mid(start, next - start));
        start = next;
    }
    return commandList;
}

void SerialManager::sendCommands(const QByteArray &commands)
{
    QList<QByteArray> commandList = splitCommands(commands);
    for(int i = commandList.size() - 1; i > 0; i--) {
        if (m_serialPort->isOpen()) {
            m_serialPort->write(commandList[i]);
            m_serialPort->waitForBytesWritten(500);
            QThread::msleep(70);
        }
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
    sendCommands(commands);

    // if (m_protocol->getApplyDateTimeCommand() != 0) {
    //     delay(100);
    // }
}

// serialmanager.cpp
void SerialManager::writeControlRange()
{
    if (!m_protocol) return;

    if (m_protocol->supportsControlFlags()) {
        uint8_t flags = m_storage->getControlFlags();
        QByteArray commands = m_protocol->buildSetControlFlagsCommand(flags);
        Logger::logInfo(QString("Writing control flags: 0x%1").arg(flags, 2, 16, QChar('0')));
        sendCommands(commands);
    }
    else if (m_protocol->supportsControlRanges()) {
        if (m_protocol->type() == "si3k") {
            int lower = m_storage->getControlRangeLower("temperature");
            int upper = m_storage->getControlRangeUpper("temperature");
            QByteArray commands = m_protocol->buildControlRangeCommands(lower, upper);
            Logger::logInfo(QString("Writing control range: %1 - %2").arg(lower).arg(upper));
            sendCommands(commands);
        }
        else if (m_protocol->type() == "2xx") {
            QByteArray commands = m_protocol->buildControlRanges8Commands(
                m_storage->getInnerTempLower(),
                m_storage->getInnerTempUpper(),
                m_storage->getOuterTempLower(),
                m_storage->getOuterTempUpper(),
                m_storage->getInnerHumidLower(),
                m_storage->getInnerHumidUpper(),
                m_storage->getOuterHumidLower(),
                m_storage->getOuterHumidUpper()
                );
            Logger::logInfo(QString("Writing 8 control ranges"));
            sendCommands(commands);
        }
    }
    else {
        Logger::logWarning("Protocol doesn't support any control settings");
    }
}