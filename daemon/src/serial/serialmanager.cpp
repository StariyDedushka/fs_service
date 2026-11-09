// serialmanager.cpp
#include "serialmanager.h"
#include <QFile>
#include <QThread>

SerialManager::SerialManager(bool verbose, QObject *parent)
    : QObject(parent)
    , m_verbose(verbose)
    , m_serialPort(nullptr)

{
    initComPort();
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
        qDebug() << "Protocol set: " << m_protocol->type();
    }
}

QString SerialManager::type() const
{
    return m_protocol ? m_protocol->type() : QString();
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

    qDebug() << "Initialized COM port";
}

bool SerialManager::autoSearchComPorts()
{
    if (!m_protocol) {
        qDebug() << "Can't start searching: no protocol set";
        return false;
    }

    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        m_serialPort->setPortName(info.portName());
        if (m_serialPort->open(QIODevice::ReadWrite)) {
            if (identifyDevice()) {
                emit deviceFound(m_protocol->type(), info.portName());
                closeSerialPort(); // closing the port because it will be blocking the application from accessing the same port
                return true;
            }
            m_serialPort->close();
        }
    }
    emit failedToConnect();
    qDebug() << "Found no devices";
    return false;
}


void SerialManager::closeSerialPort()
{
    if (m_serialPort && m_serialPort->isOpen()) {
        resetSpeed();
        m_serialPort->clear(QSerialPort::AllDirections);
        m_serialPort->close();
        emit deviceDisconnected(m_protocol ? m_protocol->type() : QString());
        emit disconnected();
    }
}

bool SerialManager::identifyDevice()
{
    if (!m_serialPort->isOpen() || !m_protocol) return false;

    QByteArray command = m_protocol->buildHandshakeCommand();
    QByteArray response = requestData(command, 50, 1000);

    if (!m_protocol->isValidHandshakeResponse(response) /*&& !tryRecoverFromSpeedConflict()*/) {
        qDebug() << "Handshake failed";
        return false;
    }
    QString deviceType = m_protocol->parseDeviceType(response);
    qDebug() << "Device identified: " << deviceType;

    return true;
}

void SerialManager::resetSpeed()
{
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildSetBaudRateCommand(9600);
    if(cmd.isEmpty()) {
        qDebug() << "Protocol doesn't support changing the baud rate";
        return;
    }
    QByteArray response = requestData(cmd, 100, 2000);
    if(response.isEmpty()) {
        qDebug() << "Couldn't reset baud rate: no response";
        return;
    }
    if(m_protocol->parseBaudRateResponse(response)) {
        qDebug() << "Succesfully negotiated a speed reset";
        m_serialPort->setBaudRate(9600);
    } else
        qDebug() << "Couldn't reset baud rate to 9600: rejected";
}

void SerialManager::setHighBaudRate()
{
    if(!m_protocol) return;
    QByteArray cmd = m_protocol->buildSetBaudRateCommand(115200);
    if(cmd.isEmpty()) {
        qDebug() << "Protocol doesn't support changing the baud rate";
        return;
    }

    m_serialPort->clear(QSerialPort::AllDirections);
    QByteArray response = requestData(cmd, 80, 600);
    if(response.isEmpty()) {
        qDebug() << "Couldn't negotiate a higher baud rate: no response";
        return;
    }

    if(m_protocol->parseBaudRateResponse(response)) {
        m_serialPort->setBaudRate(115200);
        qDebug() << "Baud rate changed on PC to 115200";

        QThread::msleep(80);

        m_serialPort->clear(QSerialPort::AllDirections);

        QByteArray testCmd = m_protocol->buildHandshakeCommand();
        QByteArray testResponse = requestData(testCmd, 100, 600);

        if(m_protocol->isValidHandshakeResponse(testResponse)) {
            qDebug() << "Device confirmed working at 115200 baud rate";
        } else {
            qDebug() << "Device NOT responding at 115200, reverting to 9600";
            resetSpeed();
            return;
        }
    } else {
        qDebug() << "Couldn't negotiate a higher baud rate: rejected";
    }
}
// currently unused
// bool SerialManager::tryRecoverFromSpeedConflict() {

//     qDebug() << "Found a possible speed conflict. Trying to recover...";
//     auto checkResponse = [=]() -> bool {
//         for(int i = 0; i < 3; i++) {
//             auto handshakeCommand = m_protocol->buildHandshakeCommand();
//             auto response = requestData(handshakeCommand, 70, 200);
//             if(m_protocol->isValidHandshakeResponse(response)) {
//                 qDebug() << "Succesfully recovered";
//                 return true;
//             }
//         }
//         return false;
//     };
//     resetSpeed();
//     if(checkResponse())
//         return true;
//     return false;
// }

qint64 SerialManager::writeFrame(const QByteArray &frame)
{
    // TMFC devices need a wake burst before the real command frame -- confirmed
    // against FSTool (the known-working reference implementation, /home/leonidas/
    // programming/qt_projects/FSTool's SerialPortManager::writeData()): without it,
    // the device's UART is still waking up and drops/corrupts the frame's leading
    // byte(s), desyncing every response that follows. Applied unconditionally to any
    // F0 EA E5-prefixed frame, matching FSTool exactly (not just for one protocol --
    // this is a transport-level device quirk, not a protocol-specific one).
    if (frame.size() >= 3
        && static_cast<uint8_t>(frame[0]) == 0xF0
        && static_cast<uint8_t>(frame[1]) == 0xEA
        && static_cast<uint8_t>(frame[2]) == 0xE5) {
        m_serialPort->write(QByteArray::fromHex("f00000"));
        m_serialPort->waitForBytesWritten(30);
        QThread::msleep(2);
    }
    return m_serialPort->write(frame);
}

QByteArray SerialManager::requestData(const QByteArray &commands,
                                      int interPacketTimeoutMs,
                                      int globalTimeoutMs)
{
    if (!m_serialPort || !m_serialPort->isOpen()) {
        qDebug() << "RequestData: port is closed";
        return {};
    }

    QByteArray result;
    QList<QByteArray> commandList = splitCommands(commands);

    for (int i = 0; i < commandList.size(); ++i) {
        m_serialPort->clear(QSerialPort::Input);

        qint64 written = writeFrame(commandList[i]);
        if (written != commandList[i].size())
            qDebug() << "Write failed: wrote " << written << " ouf of " << commandList[i].size() << " bytes";

        if (!m_serialPort->waitForBytesWritten(500)) {
            qDebug() << "Bytes written timeout";
        }

        QThread::msleep(20);
        QDeadlineTimer deadline(globalTimeoutMs);

        if (!m_serialPort->waitForReadyRead(globalTimeoutMs)) {
            qDebug() << "No response received";
            if(m_verbose)
                qDebug() << "Port error: " << m_serialPort->errorString();
            m_serialPort->clear(QSerialPort::Input);
            continue;
        }

        while (!deadline.hasExpired()) {
            QByteArray response = m_serialPort->readAll();
            if(m_protocol->parseForError(response)) {
                qDebug() << "Received an error response";
                continue;
            }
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
            writeFrame(commandList[i]);
            m_serialPort->waitForBytesWritten(500);
            QThread::msleep(70);
        }
    }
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
