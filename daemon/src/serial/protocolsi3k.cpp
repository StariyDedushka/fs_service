#include "protocolsi3k.h"

ProtocolSi3k::ProtocolSi3k(QObject *parent)
    : AbstractSerialProtocol(parent)
{
}

QByteArray ProtocolSi3k::buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const
{
    QByteArray cmd;
    cmd.resize(7);
    cmd[0] = 0xF0;
    cmd[1] = 0xEA;
    cmd[2] = 0xE5;
    cmd[3] = static_cast<char>(command);
    cmd[4] = static_cast<char>(data1);
    cmd[5] = static_cast<char>(data2);
    cmd[6] = static_cast<char>(calculateChecksum(command, data1, data2));
    return cmd;
}

bool ProtocolSi3k::isValidHandshakeResponse(const QByteArray &response) const
{
    if (response.size() < 2) return false;
    return (static_cast<uint8_t>(response[0]) == 3 &&
            static_cast<uint8_t>(response[1]) == 3);
}

QByteArray ProtocolSi3k::buildHandshakeCommand() const
{
    return buildCommand(getHandshakeCommand(), 0, 0);
}

bool ProtocolSi3k::parseForError(const QByteArray& response) const
{
    return response == 0xFC;
}

QString ProtocolSi3k::parseDeviceType(const QByteArray &response) const
{
    Q_UNUSED(response)
    return "si3k";
}

QByteArray ProtocolSi3k::buildSetBaudRateCommand(uint32_t baud) const {
    Q_UNUSED(baud)
    return {};
}

bool ProtocolSi3k::parseBaudRateResponse(const QByteArray& data) const {
    Q_UNUSED(data)
    return false;
}