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

QByteArray ProtocolSi3k::buildReadSerialNumberCommand(uint8_t shift) {
    return buildCommand(getReadSerialNumberCommand(), 0, getSerialNumberEepromStart() + shift);
}

QByteArray ProtocolSi3k::buildControlRangeReadCommand(uint8_t shift) const {
    return buildCommand(getReadControlRangeCommand(), 4, getControlRangeEepromStart() + shift);
}

QByteArray ProtocolSi3k::buildReadEepromCommand(uint8_t shift) const
{
    return buildCommand(getReadEepromCommand(), 0, shift);
}

QByteArray ProtocolSi3k::buildReadFirmwareCommand(uint8_t shift) {
    return buildCommand(getReadFirmwareCommand(), 0, getFirmwareEepromStart() + shift);
}

QByteArray ProtocolSi3k::buildWriteEepromCommand(uint8_t value, uint8_t shift) const
{
    return buildCommand(getWriteEepromCommand(), value, shift);
}

QByteArray ProtocolSi3k::buildReadLogsCommand() const
{
    return buildCommand(getReadLogsCommand(), 0, 0);
}

QByteArray ProtocolSi3k::buildReadLogTimestampCommand(uint8_t shift) const  {
    return buildCommand(getLogTimestampEepromStart(), 0, 0);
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
    bool interpolated = (raw >> 11) & 0x01;
    quint16 tbits = (raw & 0x07FF);

    // Расширение знака для 11-битного числа
    qint16 tempDeci;
    if (tbits & 0x400) {
        tempDeci = qint16(tbits | 0xF800);  // Расширяем знак
    } else {
        tempDeci = qint16(tbits);
    }

    float tempCIn = tempDeci / 10.0f;

    if (tempCIn > 100.0f) {
        tempCIn = tempCIn - 204.8f;
    }

    // Проверка на специальное значение -100.0°C (индикатор ошибки)
    if (tempDeci == -1000) {
        Data::LogPoint p;
        p.tempCIn = std::numeric_limits<float>::quiet_NaN();
        p.amount = amount;
        p.interpolated = interpolated;
        p.invalid = true;
        p.tooCold = false;
        p.tooHot = false;
        return p;
    }

    Data::LogPoint p;
    p.tempCIn = tempCIn;
    p.amount = amount;
    p.interpolated = interpolated;
    p.invalid = false;
    p.tooCold = p.tempCIn < lower;
    p.tooHot = p.tempCIn > upper;

    return p;
}

std::pair<QDateTime, QDateTime> ProtocolSi3k::parseLogStartEndTime(const QByteArray& data)
{
    if (data.size() < 8) {
        Logger::logWarning("parseLogStartEndTime: not enough data");
        return {};
    }

    auto unpackDateTime = [](quint32 pd) -> QDateTime {
        int day   =  pd        & 0x1F;
        int month = (pd >> 5)  & 0x0F;
        int year  = (pd >> 9)  & 0x7F;
        int hour  = (pd >> 16) & 0x1F;
        int min   = (pd >> 21) & 0x3F;
        return QDateTime(QDate(2000 + year, month, day), QTime(hour, min));
    };

    auto readAndDecode = [&](int byteOffset) -> QDateTime {
        if (byteOffset + 4 > data.size()) return {};
        QByteArray raw = data.mid(byteOffset, 4);
        std::swap(raw[0], raw[1]);
        std::swap(raw[2], raw[3]);
        quint32 packed = qFromLittleEndian<quint32>(
            reinterpret_cast<const quint8*>(raw.constData()));
        return unpackDateTime(packed);
    };

    auto startDt = readAndDecode(0);
    auto endDt   = readAndDecode(4);

    Logger::logInfo(QString("Log start: %1").arg(startDt.toString()));
    Logger::logInfo(QString("Log end: %1").arg(endDt.toString()));
    return {startDt, endDt};
}

QVector<Data::LogPoint> ProtocolSi3k::decodeLogOffset(const QByteArray& raw, int byteOffset,
                                                      int measureInterval, int lower, int upper)
{
    QVector<Data::LogPoint> out;
    if (byteOffset < 0 || byteOffset > 1) return out;

    const int sepIdx = raw.indexOf(';');
    if (sepIdx < 0 || sepIdx + 8 >= raw.size()) {
        Logger::logWarning("decodeLogOffset: invalid data format");
        return out;
    }

    QByteArray logs = raw.left(sepIdx);
    QByteArray dateTime = raw.mid(sepIdx + 1, 8); // ровно 8 байт

    auto [startDt, endDt] = parseLogStartEndTime(dateTime);
    if (!startDt.isValid() || !endDt.isValid()) return out;

    const int m = (logs.size() - byteOffset) / 2;
    if (m <= 0) return out;

    qint64 startSecs = startDt.toSecsSinceEpoch();

    for (int i = 0; i < m; ++i) {
        quint8 b0 = quint8(logs[byteOffset + 2*i]);
        quint8 b1 = quint8(logs[byteOffset + 2*i + 1]);
        Data::LogPoint record = decodeRecord(b1, b0, lower, upper);
        record.timestamp = startSecs + qint64(60) * i * measureInterval;
        out.push_back(record);
    }

    return out;
}

int ProtocolSi3k::scoreRecords(const QVector<Data::LogPoint>& v)
{
    int ok = 0;
    for (const auto& p : v) {
        bool tempOk = (p.tempCIn > -40.0f && p.tempCIn < 50.0f);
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

std::pair<int, int> ProtocolSi3k::parseControlRange(Sensors::ReadingType type, const QByteArray &data) const
{
    if (data.size() < 4) {
        Logger::logError(QString("parseControlRange: insufficient data size: %1 (expected 4)")
                             .arg(data.size()));
        return {0, 0};
    }

    // SI3K хранит данные в big-endian (старший байт первый)
    qint16 lowerRaw = static_cast<qint16>(
        (static_cast<quint8>(data[0]) << 8) |
        static_cast<quint8>(data[1])
        );
    qint16 upperRaw = static_cast<qint16>(
        (static_cast<quint8>(data[2]) << 8) |
        static_cast<quint8>(data[3])
        );

    int lower = lowerRaw / 10;
    int upper = upperRaw / 10;

    Logger::logInfo(QString("parseControlRange: bytes [%1, %2, %3, %4] -> raw (%5, %6) -> (%7, %8)")
                        .arg(static_cast<quint8>(data[0]))
                        .arg(static_cast<quint8>(data[1]))
                        .arg(static_cast<quint8>(data[2]))
                        .arg(static_cast<quint8>(data[3]))
                        .arg(lowerRaw).arg(upperRaw)
                        .arg(lower).arg(upper));

    return {lower, upper};
}

// std::pair<int, int> ProtocolSi3k::parseControlRange(Sensors::ReadingType type, const QByteArray &data) const
// {
//     int lowerLimit = 0;
//     int upperLimit = 0;
//     int lower = 0, upper = 0;
//     constexpr int RANGE_COUNT = 6;
//     constexpr int BYTES_PER_RANGE = 2;

//     for (int i = 0; i < RANGE_COUNT; i++) {
//         qint16 value = static_cast<qint16>((static_cast<quint8>(data[i * 2]) << 8) |
//                                            static_cast<quint8>(data[i * 2 + 1]));
//         if (i == 1) lowerLimit = value / 10;
//         if (i == 2) upperLimit = value / 10;
//     }
//     // Ожидаем 4 байта: 2 для lower, 2 для upper (big-endian)
//     if (data.size() >= 4) {
//         // SI3K хранит данные в big-endian (старший байт первый)
//         qint16 lowerRaw = static_cast<qint16>(
//             (static_cast<quint8>(data[0]) << 8) |
//             static_cast<quint8>(data[1])
//             );
//         qint16 upperRaw = static_cast<qint16>(
//             (static_cast<quint8>(data[2]) << 8) |
//             static_cast<quint8>(data[3])
//             );

//         lower = lowerRaw / 10;
//         upper = upperRaw / 10;

//         Logger::logInfo(QString("parseControlRange: bytes [%1, %2, %3, %4] -> raw (%5, %6) -> (%7, %8)")
//                             .arg(static_cast<quint8>(data[0]))
//                             .arg(static_cast<quint8>(data[1]))
//                             .arg(static_cast<quint8>(data[2]))
//                             .arg(static_cast<quint8>(data[3]))
//                             .arg(lowerRaw).arg(upperRaw)
//                             .arg(lower).arg(upper));
//     } else {
//         Logger::logError(QString("parseControlRange: insufficient data size: %1 (expected 4)")
//                              .arg(data.size()));
//     }
//     return { lower, upper };
// }

QByteArray ProtocolSi3k::buildControlRangeCommands(int lower, int upper) const
{
    QByteArray commands;
    int16_t lowerRaw = lower * 10;
    int16_t upperRaw = upper * 10;

    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(lowerRaw >> 8),
                                            getControlRangeEepromStart()));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(lowerRaw & 0xFF),
                                            getControlRangeEepromStart() + 1));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(upperRaw >> 8),
                                            getControlRangeEepromStart() + 2));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(upperRaw & 0xFF),
                                            getControlRangeEepromStart() + 3));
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
// ==================== CONTROL FLAGS (заглушка) ====================
uint8_t ProtocolSi3k::getControlFlagsEeprom() const
{
    return 0;
}

uint8_t ProtocolSi3k::getControlFlagsEepromLength() const
{
    return 0;
}

uint8_t ProtocolSi3k::parseControlFlags(const QByteArray &data) const
{
    Q_UNUSED(data);
    return 0;
}

QByteArray ProtocolSi3k::buildSetControlFlagsCommand(uint8_t flags) const
{
    Q_UNUSED(flags);
    qWarning() << "ProtocolSi3k::buildSetControlFlagsCommand: not supported";
    return QByteArray();
}


// ==================== CONTROL RANGES 8 (заглушка) ====================
QByteArray ProtocolSi3k::buildControlRanges8Commands(int inTempLower, int inTempUpper,
                                                     int outTempLower, int outTempUpper,
                                                     int inHumidLower, int inHumidUpper,
                                                     int outHumidLower, int outHumidUpper) const
{
    Q_UNUSED(inTempLower); Q_UNUSED(inTempUpper);
    Q_UNUSED(outTempLower); Q_UNUSED(outTempUpper);
    Q_UNUSED(inHumidLower); Q_UNUSED(inHumidUpper);
    Q_UNUSED(outHumidLower); Q_UNUSED(outHumidUpper);
    qWarning() << "ProtocolSi3k::buildControlRanges8Commands: not supported";
    return QByteArray();
}

void ProtocolSi3k::parseControlRanges8(const QByteArray &data,
                                       int &inTempLower, int &inTempUpper,
                                       int &outTempLower, int &outTempUpper,
                                       int &inHumidLower, int &inHumidUpper,
                                       int &outHumidLower, int &outHumidUpper) const
{
    Q_UNUSED(data);
    Q_UNUSED(inTempLower); Q_UNUSED(inTempUpper);
    Q_UNUSED(outTempLower); Q_UNUSED(outTempUpper);
    Q_UNUSED(inHumidLower); Q_UNUSED(inHumidUpper);
    Q_UNUSED(outHumidLower); Q_UNUSED(outHumidUpper);
    qWarning() << "ProtocolSi3k::parseControlRanges8: not supported";
}

// ==================== ТИП ПОДДЕРЖКИ ====================
bool ProtocolSi3k::supportsControlFlags() const
{
    return false;
}

bool ProtocolSi3k::supportsControlRanges() const
{
    return true;
}