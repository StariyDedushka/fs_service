// serialtransport.cpp
#include "serialtransport.h"
#include "logging.h"
#include <QThread>
#include <QDeadlineTimer>

SerialTransport::SerialTransport(QObject *parent)
    : QObject(parent)
{
}

SerialTransport::~SerialTransport()
{
    delete m_serialPort;
}

void SerialTransport::initPort()
{
    if (thread() != QThread::currentThread()) {
        qWarning() << "SerialTransport::initPort called from wrong thread!";
        QMetaObject::invokeMethod(this, &SerialTransport::initPort, Qt::QueuedConnection);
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

    connect(m_serialPort, &QSerialPort::errorOccurred, this, &SerialTransport::onPortError);

    Logger::logInfo("Initialized COM port");
}

bool SerialTransport::open()
{
    if (!m_serialPort) return false;
    // Idempotency guard: re-opening an already-open QSerialPort fails or
    // misbehaves per-platform instead of cleanly reconnecting. Callers used to
    // have to remember to close() first themselves -- nothing did, on the path
    // the Setup Wizard's first search takes after any prior connect in the same
    // run, producing an instant spurious failure instead of a real scan. Closing
    // here instead makes every caller of open()/openNamed() safe by construction.
    if (m_serialPort->isOpen())
        close();
    if (!m_serialPort->open(QIODevice::ReadWrite))
        return false;
    emit opened();
    return true;
}

bool SerialTransport::openNamed(const QString &portName)
{
    if (!m_serialPort) return false;
    m_serialPort->setPortName(portName);
    return open();
}

void SerialTransport::close()
{
    if (m_serialPort && m_serialPort->isOpen()) {
        m_serialPort->close();
        emit closed();
    }
}

bool SerialTransport::isOpen() const
{
    return m_serialPort && m_serialPort->isOpen();
}

QString SerialTransport::portName() const
{
    return m_serialPort ? m_serialPort->portName() : QString();
}

void SerialTransport::setPortName(const QString &name)
{
    if (m_serialPort) m_serialPort->setPortName(name);
}

uint8_t SerialTransport::portNumber() const
{
    if (!m_serialPort) return 0;
    QString port = m_serialPort->portName();
    QString numberPort;
    for (int i = 3; i < port.size(); ++i) {
        numberPort += port[i];
    }
    return numberPort.toUInt();
}

void SerialTransport::setBaudRate(qint32 baud)
{
    if (m_serialPort) m_serialPort->setBaudRate(baud);
}

void SerialTransport::clear(QSerialPort::Directions dirs)
{
    if (m_serialPort) m_serialPort->clear(dirs);
}

void SerialTransport::flush()
{
    if (m_serialPort) m_serialPort->flush();
}

qint64 SerialTransport::writeFrame(const QByteArray &frame)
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

QByteArray SerialTransport::requestData(const QByteArray &commands,
                                        int interPacketTimeoutMs,
                                        int globalTimeoutMs,
                                        const std::function<bool(const QByteArray&)> &errorCheck)
{
    if (!m_serialPort || !m_serialPort->isOpen()) {
        Logger::logError("requestData: port is not open");
        return {};
    }

    QByteArray result;
    QList<QByteArray> commandList = splitCommands(commands);

    for (int i = 0; i < commandList.size(); ++i) {
        m_serialPort->clear(QSerialPort::Input);

        qint64 written = writeFrame(commandList[i]);
        if (written != commandList[i].size()) {
            Logger::logWarning(QString("Write failed: wrote %1 of %2 bytes")
                                   .arg(written).arg(commandList[i].size()));
        }

        if (!m_serialPort->waitForBytesWritten(500)) {
            Logger::logWarning("Bytes written timeout");
        }

        QThread::msleep(60);
        QDeadlineTimer deadline(globalTimeoutMs);

        if (!m_serialPort->waitForReadyRead(globalTimeoutMs)) {
            Logger::logWarning("No response received");
            Logger::logWarning(QString("Port error: %1").arg(m_serialPort->errorString()));
            m_serialPort->clear(QSerialPort::Input);
            continue;
        }

        while (!deadline.hasExpired()) {
            QByteArray response = m_serialPort->readAll();
            if (errorCheck && errorCheck(response))
                Logger::logWarning("Received an error response");
            result.append(response);
            if (!m_serialPort->waitForReadyRead(interPacketTimeoutMs)) {
                break;
            }
        }
    }
    return result;
}

QList<QByteArray> SerialTransport::splitCommands(const QByteArray& commands)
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

void SerialTransport::sendCommands(const QByteArray &commands)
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

void SerialTransport::onPortError(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError)
        return;
    emit errorOccurred(error);
}
