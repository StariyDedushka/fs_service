// serialconnectionmanager.cpp
#include "serialconnectionmanager.h"
#include "logging.h"
#include <QThread>

SerialConnectionManager::SerialConnectionManager(SerialTransport *transport,
                                                 std::function<AbstractSerialProtocol*()> protocolAccessor,
                                                 std::function<QByteArray(const QByteArray&, int, int)> requestData)
    : m_transport(transport)
    , m_protocolAccessor(std::move(protocolAccessor))
    , m_requestData(std::move(requestData))
{
}

SerialConnectionManager::IdentifyResult SerialConnectionManager::identifyDevice()
{
    IdentifyResult result;
    auto *proto = protocol();
    if (!m_transport->isOpen() || !proto)
        return result;

    QByteArray command = proto->buildHandshakeCommand();
    QByteArray response = m_requestData(command, 70, 600);
    QByteArray stateRaw = m_requestData(proto->buildReadStateCommand(), 50, 500);

    if (!proto->isValidHandshakeResponse(response)) {
        Logger::logWarning("Handshake failed");
        return result;
    }

    result.deviceType = proto->parseDeviceType(response);
    Logger::logInfo(QString("Device identified: %1").arg(result.deviceType));

    result.state = static_cast<Device::DeviceState>(proto->parseDeviceState(stateRaw));
    Logger::logInfo(QString("Device state: %1").arg(result.state));
    result.success = true;
    return result;
}

SerialConnectionManager::ScanResult SerialConnectionManager::autoSearchComPorts()
{
    ScanResult result;
    auto *proto = protocol();
    if (!proto) {
        Logger::logError("No protocol set");
        return result;
    }

    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        if (m_transport->openNamed(info.portName())) {
            auto identify = identifyDevice();
            if (identify.success) {
                result.found = true;
                result.deviceType = proto->type();
                result.port = info.portName();
                result.state = identify.state;
                return result;
            }
            m_transport->close();
        }
    }
    Logger::logError("autoSearchComPorts found no devices");
    return result;
}

bool SerialConnectionManager::tryRecoverFromSpeedConflict()
{
    Logger::logWarning("Found a possible speed conflict. Trying to recover...");
    auto *proto = protocol();
    if (!proto)
        return false;

    auto checkResponse = [this, proto]() -> bool {
        for (int i = 0; i < 3; i++) {
            auto handshakeCommand = proto->buildHandshakeCommand();
            auto response = m_requestData(handshakeCommand, 70, 400);
            if (proto->isValidHandshakeResponse(response)) {
                Logger::logInfo("Succesfully recovered.");
                return true;
            }
        }
        return false;
    };

    setHighBaudRate();
    checkResponse();

    resetSpeed();
    return checkResponse();
}

void SerialConnectionManager::resetSpeed()
{
    auto *proto = protocol();
    if (!proto)
        return;

    QByteArray cmd = proto->buildResetBaudRateCommand();
    if (cmd.isEmpty()) {
        Logger::logInfo("Protocol doesn't support changing the baud rate");
        return;
    }

    QByteArray response = m_requestData(cmd, 100, 2000);
    if (response.isEmpty()) {
        Logger::logWarning("Couldn't reset baud rate: no response, forcing PC port back to 9600 anyway");
    } else if (proto->parseResetBaudRateResponse(response)) {
        Logger::logInfo("Succesfully negotiated a speed reset");
    } else {
        Logger::logWarning("Couldn't reset baud rate to 9600: rejected, forcing PC port back to 9600 anyway");
    }

    // 9600 is the standard speed for everything except log transfer. Always resync the
    // PC side back to it, even if the device's acknowledgment was lost or malformed —
    // otherwise the QSerialPort object stays stuck at 115200 and every subsequent
    // handshake silently fails.
    m_transport->setBaudRate(9600);
    QThread::msleep(120);
}

void SerialConnectionManager::setHighBaudRate()
{
    auto *proto = protocol();
    if (!proto)
        return;

    QByteArray cmd = proto->buildSetBaudRateCommand(115200);
    if (cmd.isEmpty()) {
        Logger::logInfo("Protocol doesn't support changing the baud rate");
        return;
    }

    m_transport->clear(QSerialPort::AllDirections);
    QByteArray response = m_requestData(cmd, 80, 600);
    if (response.isEmpty()) {
        Logger::logWarning("Couldn't negotiate a higher baud rate: no response");
        return;
    }

    if (proto->parseBaudRateResponse(response)) {
        m_transport->setBaudRate(115200);
        Logger::logInfo("Baud rate changed on PC to 115200");

        QThread::msleep(120);

        m_transport->clear(QSerialPort::AllDirections);

        QByteArray testCmd = proto->buildReadLogSizeCommand();
        QByteArray testResponse = m_requestData(testCmd, 100, 600);

        if (!testResponse.isEmpty()) {
            Logger::logInfo("Device confirmed working at 115200 baud rate");
        } else {
            Logger::logWarning("Device NOT responding at 115200, reverting to 9600");
            resetSpeed();
        }
    } else {
        Logger::logWarning("Couldn't negotiate a higher baud rate: rejected");
    }
}
