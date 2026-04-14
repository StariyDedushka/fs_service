#include "protocolsi3k.h"
#include "serialmanager.h"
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

QVector<Data::LogPoint> ProtocolSi3k::parseLogs(const QByteArray &data, int interval)
{
    return decodeWithAutoAlign(data, interval, -40, 50);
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


Data::LogPoint ProtocolSi3k::decodeRecord(quint8 b0, quint8 b1, int lower, int upper)
{
    quint16 raw = quint16(b0) | (quint16(b1) << 8);
    quint8 amount = (raw >> 12) & 0xF;
    quint16 tbits = (raw & 0x07FF);
    qint16 tempDeci;
    if (tbits & 0x400)
        tempDeci = qint16(tbits | 0xF800);
    else
        tempDeci = qint16(tbits);

    Data::LogPoint p;
    p.tempC = tempDeci / 10.0f;
    p.amount = amount;
    p.outofbounds = (p.tempC <= lower || p.tempC >= upper);

    return p;
}

std::pair<QDateTime, QDateTime> ProtocolSi3k::parseLogStartEndTime(const QByteArray& data)
{
    auto unpackDateTime = [](quint32 pd) -> QDateTime {
        int day   =  pd        & 0x1F;
        int month = (pd >> 5)  & 0x0F;
        int year  = (pd >> 9)  & 0x7F;
        int hour  = (pd >> 16) & 0x1F;
        int min   = (pd >> 21) & 0x3F;
        return QDateTime(QDate(2000 + year, month, day), QTime(hour, min));
    };

    auto readAndDecode = [&](int baseOffset) -> QDateTime {
        QByteArray raw = data;

        // change endianess
        std::swap(raw[0], raw[1]);
        std::swap(raw[2], raw[3]);

        quint32 packed = qFromLittleEndian<quint32>(
            reinterpret_cast<const quint8*>(raw.constData())
            );
        return unpackDateTime(packed);
    };
    auto startDt = readAndDecode(4);
    auto endDt   = readAndDecode(8);
    Logger::logInfo(QString("Log start from device: %1").arg(startDt.toString()).toStdString());
    Logger::logInfo(QString("Log end from device: %1").arg(endDt.toString()).toStdString());
    return {startDt, endDt};
}

QVector<Data::LogPoint> ProtocolSi3k::decodeLogOffset(const QByteArray& raw, int byteOffset,
                                                      int measureInterval, int lower, int upper)
{
    QVector<Data::LogPoint> out;
    if (byteOffset < 0 || byteOffset > 1) return out;

    auto [startDt, endDt] = parseLogStartEndTime(raw);
    if (!startDt.isValid() || !endDt.isValid()) {
        return out;
    }

    const int m = (raw.size() - byteOffset) / 2;
    if (m <= 0) return out;

    qint64 startSecs = startDt.toSecsSinceEpoch();

    for (int i = 0; i < m; ++i) {
        quint8 b0 = quint8(raw[byteOffset + 2*i]);
        quint8 b1 = quint8(raw[byteOffset + 2*i + 1]);
        Data::LogPoint record = decodeRecord(b0, b1, lower, upper);
        record.timestamp = startSecs + qint64(60) * i * measureInterval;
        out.push_back(record);
    }

    return out;
}

int ProtocolSi3k::scoreRecords(const QVector<Data::LogPoint>& v)
{
    int ok = 0;
    for (const auto& p : v) {
        bool tempOk = (p.tempC > -40.0f && p.tempC < 50.0f);
        bool amtOk = (p.amount <= 15);
        if (tempOk && amtOk) ++ok;
    }
    return ok;
}

QVector<Data::LogPoint> ProtocolSi3k::decodeWithAutoAlign(const QByteArray& raw,
                                                          int measureInterval, int lower, int upper)
{
    auto r0 = decodeLogOffset(raw, 0, measureInterval, lower, upper);
    auto r1 = decodeLogOffset(raw, 1, measureInterval, lower, upper);
    int s0 = scoreRecords(r0);
    int s1 = scoreRecords(r1);
    return (s1 > s0) ? r1 : r0;
}

// QVector<Data::LogPoint> ProtocolSi3k::parseLogsWithTimestamp(const QByteArray& data, int measureInterval)
// {
//     Q_UNUSED(measureInterval)
//     return parseLogs(data);
// }

// ==================== ОСТАЛЬНЫЕ МЕТОДЫ SI3K ====================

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
        quint32 num = static_cast<uint8_t>(data[3]) |
                      (static_cast<uint32_t>(static_cast<uint8_t>(data[2])) << 8) |
                      (static_cast<uint32_t>(static_cast<uint8_t>(data[1])) << 16) |
                      (static_cast<uint32_t>(static_cast<uint8_t>(data[0])) << 24);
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