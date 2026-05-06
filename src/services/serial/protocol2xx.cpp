#include "protocol2xx.h"
#include <QDebug>

Protocol2xx::Protocol2xx(QObject *parent)
    : AbstractSerialProtocol(parent)
{
}

uint8_t Protocol2xx::calculateChecksum(uint8_t cmd, uint8_t data1, uint8_t data2) const
{
    return static_cast<uint8_t>((cmd + data1 + data2) & 0xFF);
}

QByteArray Protocol2xx::buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const
{
    QByteArray cmd;
    cmd.resize(7);
    cmd[0] = static_cast<char>(0xF0);
    cmd[1] = static_cast<char>(0xEA);
    cmd[2] = static_cast<char>(0xE5);
    cmd[3] = static_cast<char>(command);
    cmd[4] = static_cast<char>(data1);
    cmd[5] = static_cast<char>(data2);
    cmd[6] = static_cast<char>(calculateChecksum(command, data1, data2));
    return cmd;
}

bool Protocol2xx::isValidHandshakeResponse(const QByteArray &response) const
{
    if (response.size() < 3) return false;

    QByteArray deviceName = response.left(3);
    return response.left(3) == "212";
        // return (response.size() >= 3 &&
        //     static_cast<uint8_t>(response[0]) == 2 &&
        //     static_cast<uint8_t>(response[1]) == 1 &&
        //     static_cast<uint8_t>(response[2]) == 2);
}

QString Protocol2xx::parseDeviceType(const QByteArray &response) const
{
    Q_UNUSED(response)
    return "212";
}

QByteArray Protocol2xx::encodeDateTime(const QDateTime &dateTime) const
{
    QByteArray result;
    result.resize(5);
    result[0] = static_cast<char>(dateTime.time().hour());
    result[1] = static_cast<char>(dateTime.time().minute());
    result[2] = static_cast<char>(dateTime.date().day());
    result[3] = static_cast<char>(dateTime.date().month());
    result[4] = static_cast<char>(dateTime.date().year() % 100);
    return result;
}

QDateTime Protocol2xx::decodeDateTime(const QByteArray &data) const
{
    if (data.size() < 5) return QDateTime();

    QDateTime dt;
    dt.setTime(QTime(static_cast<uint8_t>(data[0]),
                     static_cast<uint8_t>(data[1]), 0));
    dt.setDate(QDate(2000 + static_cast<uint8_t>(data[4]),
                     static_cast<uint8_t>(data[3]),
                     static_cast<uint8_t>(data[2])));
    return dt;
}

QByteArray Protocol2xx::buildSetDateTimeCommands(const QDateTime &dt) const
{
    QByteArray encoded = encodeDateTime(dt);
    QByteArray commands;

    if (encoded.size() >= 5) {
        commands.append(buildCommand(getWriteDateTimeCommand(),
                                     static_cast<uint8_t>(encoded[0]),
                                     static_cast<uint8_t>(encoded[1])));
        commands.append(buildCommand(0x28,
                                     static_cast<uint8_t>(encoded[4]), 0));
        commands.append(buildCommand(0x29,
                                     static_cast<uint8_t>(encoded[3]),
                                     static_cast<uint8_t>(encoded[2])));
    }
    return commands;
}

QByteArray Protocol2xx::buildReadEepromCommand(uint8_t address) const
{
    return buildCommand(getReadEepromCommand(), 0, address);
}

QByteArray Protocol2xx::buildReadFirmwareCommand(uint8_t address) {
    return buildCommand(getReadFirmwareCommand(), 0, address);
}

QByteArray Protocol2xx::buildReadSerialNumberCommand(uint8_t address) {
    return buildCommand(getReadSerialNumberCommand(), 0, address);
}

QByteArray Protocol2xx::buildWriteEepromCommand(uint8_t value, uint8_t address) const
{
    return buildCommand(getWriteEepromCommand(), value, address);
}

QByteArray Protocol2xx::buildReadLogsCommand() const
{
    return buildCommand(getReadLogsCommand(), 0, 0);
}

QByteArray Protocol2xx::buildReadLogSizeCommand() const
{
    return buildCommand(getReadLogSizeCommand(), 0, 0);
}

QVector<Data::LogPoint> Protocol2xx::parseLogs(const QByteArray &data, int interval)
{
    Q_UNUSED(data);
    Q_UNUSED(interval);
    return QVector<Data::LogPoint>();
}

uint32_t Protocol2xx::parseLogSize(const QByteArray &data) const
{
    if (data.size() >= 4) {
        return static_cast<uint8_t>(data[0]) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[1])) << 8) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[2])) << 16) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[3])) << 24);
    }
    return 0;
}

std::pair<QDateTime, QDateTime> Protocol2xx::parseLogStartEndTime(const QByteArray& data)
{
    Q_UNUSED(data);
    return {};
}

QByteArray Protocol2xx::buildReadInspectionsCommand() const
{
    return buildCommand(getReadInspectionsCommand(), 0, 0);
}

QByteArray Protocol2xx::buildReadInspectionsSizeCommand() const
{
    return buildCommand(getReadInspectionsSizeCommand(), 0, 0);
}

int Protocol2xx::parseInspectionsSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
}

QString Protocol2xx::parseFirmwareVersion(const QByteArray &data) const
{
    QString version;
    for (char c : data) {
        version += QString::number(static_cast<uint8_t>(c));
    }
    return version;
}

QString Protocol2xx::parseSerialNumber(const QByteArray &data) const
{
    QString sn;
    // the SN on the 212 system is received via the handshake 0x15 command
    // the answer is 32 bytes long, so we need to single out the SN from that answer
    // the sn is stored in bytes 10..15
    for(int i = 10; i < 16; ++i) {
        sn += QString::number(static_cast<uint8_t>(data[i]));
    }
    return sn;
}

int Protocol2xx::parseTimezone(const QByteArray &data) const
{
    Q_UNUSED(data);
    return 0;
}

QByteArray Protocol2xx::encodeTimezone(int timezone) const
{
    Q_UNUSED(timezone);
    return QByteArray();
}

// protocol2xx.cpp

std::pair<int, int> Protocol2xx::parseControlRange(Sensors::ReadingType type, const QByteArray &data) const
{
    if (data.size() < 8) {
        qWarning() << "Protocol2xx::parseControlRangeByType: insufficient data" << data.size();
        return {0, 0};
    }

    switch (type) {
    case Sensors::TemperatureIn:
        return {static_cast<int8_t>(data[0]), static_cast<int8_t>(data[1])};
    case Sensors::TemperatureOut:
        return {static_cast<int8_t>(data[2]), static_cast<int8_t>(data[3])};
    case Sensors::HumidityIn:
        return {static_cast<int8_t>(data[4]), static_cast<int8_t>(data[5])};
    case Sensors::HumidityOut:
        return {static_cast<int8_t>(data[6]), static_cast<int8_t>(data[7])};
    default:
        qWarning() << "Protocol2xx::parseControlRangeByType: unknown type" << static_cast<int>(type);
        return {0, 0};
    }
}

uint8_t Protocol2xx::getControlFlagsEeprom() const
{
    return 0;
}

uint8_t Protocol2xx::getControlFlagsEepromLength() const
{
    return 0;
}

uint8_t Protocol2xx::parseControlFlags(const QByteArray &data) const
{
    Q_UNUSED(data);
    return 0;
}

QByteArray Protocol2xx::buildSetControlFlagsCommand(uint8_t flags) const
{
    Q_UNUSED(flags);
    qWarning() << "Protocol2xx::buildSetControlFlagsCommand: not supported";
    return QByteArray();
}

QByteArray Protocol2xx::buildControlRangeCommands(int lower, int upper) const
{
    Q_UNUSED(lower);
    Q_UNUSED(upper);
    qWarning() << "Protocol2xx::buildControlRangeCommands: not supported, use buildControlRanges8Commands";
    return QByteArray();
}

QByteArray Protocol2xx::buildControlRanges8Commands(int inTempLower, int inTempUpper,
                                                    int outTempLower, int outTempUpper,
                                                    int inHumidLower, int inHumidUpper,
                                                    int outHumidLower, int outHumidUpper) const
{
    QByteArray commands;

    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(inTempLower), 0x44));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(inTempUpper), 0x45));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(outTempLower), 0x46));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(outTempUpper), 0x47));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(inHumidLower), 0x48));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(inHumidUpper), 0x49));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(outHumidLower), 0x4A));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(outHumidUpper), 0x4B));

    return commands;
}

void Protocol2xx::parseControlRanges8(const QByteArray &data,
                                      int &inTempLower, int &inTempUpper,
                                      int &outTempLower, int &outTempUpper,
                                      int &inHumidLower, int &inHumidUpper,
                                      int &outHumidLower, int &outHumidUpper) const
{
    if (data.size() < 8) {
        qWarning() << "Protocol2xx::parseControlRanges8: insufficient data size" << data.size();
        return;
    }

    inTempLower = static_cast<int8_t>(data[0]);
    inTempUpper = static_cast<int8_t>(data[1]);
    outTempLower = static_cast<int8_t>(data[2]);
    outTempUpper = static_cast<int8_t>(data[3]);
    inHumidLower = static_cast<int8_t>(data[4]);
    inHumidUpper = static_cast<int8_t>(data[5]);
    outHumidLower = static_cast<int8_t>(data[6]);
    outHumidUpper = static_cast<int8_t>(data[7]);

    qDebug() << "Protocol2xx::parseControlRanges8:"
             << "inT" << inTempLower << inTempUpper
             << "outT" << outTempLower << outTempUpper
             << "inH" << inHumidLower << inHumidUpper
             << "outH" << outHumidLower << outHumidUpper;
}

// uint8_t Protocol2xx::getSensorSelectEeprom() const
// {
//     return 0;
// }

// bool Protocol2xx::parseSensorSelect(const QByteArray &data) const
// {
//     Q_UNUSED(data);
//     return true;
// }

// QByteArray Protocol2xx::buildSetSensorSelectCommand(bool useInner) const
// {
//     Q_UNUSED(useInner);
//     qWarning() << "Protocol2xx::buildSetSensorSelectCommand: not supported";
//     return QByteArray();
// }

bool Protocol2xx::supportsControlFlags() const
{
    return false;
}

bool Protocol2xx::supportsControlRanges() const
{
    return true;
}

void Protocol2xx::parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const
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