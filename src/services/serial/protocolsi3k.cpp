#include "protocolsi3k.h"
#include <QtEndian>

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

    // Проверяем, что ответ содержит "si3k"
    return (response.size() >= 2 &&
            static_cast<uint8_t>(response[0]) == 3 &&
            static_cast<uint8_t>(response[1]) == 3);
}

QString ProtocolSi3k::parseDeviceType(const QByteArray &response) const
{
    Q_UNUSED(response)
    return "si3k";
}

QByteArray ProtocolSi3k::encodeDateTime(const QDateTime &dateTime) const
{
    QByteArray result(5, 0);
    result[0] = static_cast<char>(dateTime.date().day());
    result[1] = static_cast<char>(dateTime.date().month());
    result[2] = static_cast<char>(dateTime.date().year() - 2000);
    result[3] = static_cast<char>(dateTime.time().hour());
    result[4] = static_cast<char>(dateTime.time().minute());
    return result;
}

QDateTime ProtocolSi3k::decodeDateTime(const QByteArray &data) const
{
    if (data.size() < 5) return QDateTime();

    QDateTime dt;
    dt.setDate(QDate(2000 + static_cast<uint8_t>(data[2]),
                     static_cast<uint8_t>(data[1]),
                     static_cast<uint8_t>(data[0])));
    dt.setTime(QTime(static_cast<uint8_t>(data[3]),
                     static_cast<uint8_t>(data[4]), 0));
    return dt;
}

QByteArray ProtocolSi3k::buildSetDateTimeCommands(const QDateTime &dt) const
{
    QByteArray encoded = encodeDateTime(dt);
    QByteArray commands;

    for (int i = 0; i < encoded.size(); ++i) {
        commands.append(buildCommand(getWriteDateTimeCommand(),
                                     static_cast<uint8_t>(encoded[i]), i));
    }
    commands.append(buildCommand(getApplyDateTimeCommand(), 0, 0));

    return commands;
}

QByteArray ProtocolSi3k::buildReadEepromCommand(uint8_t address) const
{
    return buildCommand(getReadEepromCommand(), 0, address);
}

QByteArray ProtocolSi3k::buildWriteEepromCommand(uint8_t address, uint8_t value) const
{
    return buildCommand(getWriteEepromCommand(), value, address);
}

QByteArray ProtocolSi3k::buildReadLogsCommand() const
{
    return buildCommand(getReadLogsCommand(), 0, 0);
}

QByteArray ProtocolSi3k::buildReadLogSizeCommand() const
{
    return buildCommand(getReadLogSizeCommand(), 0, 0);
}

QVector<Data::LogPoint> ProtocolSi3k::parseLogs(const QByteArray &data) const
{
    QVector<Data::LogPoint> logs;
    // Парсинг логов Si3k (2 байта на запись)
    for (int i = 0; i < data.size() - 1; i += 2) {
        Data::LogPoint point;
        quint16 raw = static_cast<uint8_t>(data[i]) | (static_cast<uint8_t>(data[i + 1]) << 8);
        point.amount = (raw >> 12) & 0xF;
        qint16 tempRaw = raw & 0x07FF;
        if (tempRaw & 0x0400) {
            tempRaw |= 0xF800;
        }
        point.tempC = tempRaw / 10.0f;
        logs.append(point);
    }
    return logs;
}

uint32_t ProtocolSi3k::parseLogSize(const QByteArray &data) const
{
    if (data.size() >= 4) {
        return static_cast<uint8_t>(data[0]) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[1])) << 8) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[2])) << 16) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[3])) << 24);
    }
    return 0;
}

QByteArray ProtocolSi3k::buildReadInspectionsCommand() const
{
    return buildCommand(getReadInspectionsCommand(), 0, 0);
}

QByteArray ProtocolSi3k::buildReadInspectionsSizeCommand() const
{
    return buildCommand(getReadInspectionsSizeCommand(), 0, 0);
}

int ProtocolSi3k::parseInspectionsSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
}

QString ProtocolSi3k::parseFirmwareVersion(const QByteArray &data) const
{
    if (data.size() >= 3) {
        return QStringLiteral("fsm-%1.%2.%3")
        .arg(static_cast<uint8_t>(data[0]), 2, 10, QChar('0'))
            .arg(static_cast<uint8_t>(data[1]), 2, 10, QChar('0'))
            .arg(static_cast<uint8_t>(data[2]), 2, 10, QChar('0'));
    }
    return QString();
}

QString ProtocolSi3k::parseSerialNumber(const QByteArray &data) const
{
    if (data.size() >= 4) {
        quint32 num = qFromLittleEndian<quint32>(
            reinterpret_cast<const uchar*>(data.constData()));
        return QString::number(num);
    }
    return QString();
}

int ProtocolSi3k::parseTimezone(const QByteArray &data) const
{
    return data.toInt();
}

QByteArray ProtocolSi3k::encodeTimezone(int timezone) const
{
    return QByteArray::number(timezone);
}

void ProtocolSi3k::parseControlRange(const QByteArray &data, int &lower, int &upper) const
{
    if (data.size() >= 4) {
        lower = static_cast<int16_t>((static_cast<uint8_t>(data[0]) << 8) |
                                     static_cast<uint8_t>(data[1])) / 10;
        upper = static_cast<int16_t>((static_cast<uint8_t>(data[2]) << 8) |
                                     static_cast<uint8_t>(data[3])) / 10;
    }
}

QByteArray ProtocolSi3k::buildControlRangeCommands(int lower, int upper) const
{
    QByteArray commands;
    int16_t lowerRaw = lower * 10;
    int16_t upperRaw = upper * 10;

    commands.append(buildWriteEepromCommand(getControlRangeEepromStart(),
                                            static_cast<uint8_t>(lowerRaw >> 8)));
    commands.append(buildWriteEepromCommand(getControlRangeEepromStart() + 1,
                                            static_cast<uint8_t>(lowerRaw & 0xFF)));
    commands.append(buildWriteEepromCommand(getControlRangeEepromStart() + 2,
                                            static_cast<uint8_t>(upperRaw >> 8)));
    commands.append(buildWriteEepromCommand(getControlRangeEepromStart() + 3,
                                            static_cast<uint8_t>(upperRaw & 0xFF)));
    return commands;
}

void ProtocolSi3k::parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const
{
    if (data.size() >= 8) {
        uint16_t rawTemp = (static_cast<uint16_t>(static_cast<uint8_t>(data[0]) << 8)) |
                           static_cast<uint8_t>(data[1]);
        uint16_t rawHumid = (static_cast<uint16_t>(static_cast<uint8_t>(data[4]) << 8)) |
                            static_cast<uint8_t>(data[5]);
        temp = rawTemp * 0.1f;
        humid = rawHumid * 0.1f;
    }
}