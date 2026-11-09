#include "protocol102.h"

Protocol102::Protocol102(QObject *parent)
    : AbstractSerialProtocol(parent)
{
}

QByteArray Protocol102::buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const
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

bool Protocol102::isValidHandshakeResponse(const QByteArray &response) const
{
    if (response.size() < 3) return false;
    return response.left(3) == "102";
}

QByteArray Protocol102::buildHandshakeCommand() const
{
    return buildCommand(getHandshakeCommand(), 0, 0);
}

bool Protocol102::parseForError(const QByteArray& response) const
{
    Q_UNUSED(response)
    return false;
}

QString Protocol102::parseDeviceType(const QByteArray &response) const
{
    Q_UNUSED(response)
    return "102";
}


QByteArray Protocol102::buildSetBaudRateCommand(uint32_t baud) const {
    if(baud < 9600 || baud > 115200)
        return QByteArray();
    int q = baud / 100;
    uint8_t arg1 = static_cast<uint8_t>(q / 100);
    uint8_t arg2 = static_cast<uint8_t>(q % 100);
    return buildCommand(230, arg1, arg2);
}

bool Protocol102::parseBaudRateResponse(const QByteArray& data) const {
    if(data.contains(static_cast<char>(230)))
        return true;
    return false;
}