// protocols/si3k/protocolsi3k.cpp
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
    return (response.size() >= 2 &&
            static_cast<uint8_t>(response[0]) == 3 &&
            static_cast<uint8_t>(response[1]) == 3);
}

QByteArray ProtocolSi3k::buildHandshakeCommand() const {
    return buildCommand(getHandshakeCommand(), 0, 0);
}

bool ProtocolSi3k::parseForError(const QByteArray& response) const {
    return response == 0xFC;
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

QByteArray ProtocolSi3k::buildReadSerialNumberCommand(uint8_t shift)
{
    return buildCommand(getReadSerialNumberCommand(), 0, getSerialNumberEepromStart() + shift);
}

QByteArray ProtocolSi3k::buildReadLogTimestampCommand(uint8_t shift) const
{
    return buildCommand(getReadEepromCommand(), 0, getLogTimestampEepromStart() + shift);
}

QByteArray ProtocolSi3k::buildControlRangeReadCommand() const
{
    QByteArray commands;
    for(int i = 0; i < getControlRangeEepromLength(); i++)
        commands.append(buildCommand(getReadControlRangeCommand(), 0, getControlRangeEepromStart() + i));
    return commands;
}

QByteArray ProtocolSi3k::buildReadEepromCommand(uint8_t shift) const
{
    return buildCommand(getReadEepromCommand(), 0, shift);
}

QByteArray ProtocolSi3k::buildReadFirmwareCommand(uint8_t shift)
{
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

QByteArray ProtocolSi3k::buildReadLogSizeCommand() const
{
    return buildCommand(getReadLogSizeCommand(), 0, 0);
}

QByteArray ProtocolSi3k::buildReadMeasureIntervalCommand() const
{
    return buildCommand(getReadEepromCommand(), 0, getMeasureIntervalEeprom());
}

QByteArray ProtocolSi3k::buildReadStartDelayCommand() const
{
    return buildCommand(getReadEepromCommand(), 0, getStartDelayEeprom());
}

ProcessedLogBatch ProtocolSi3k::parseLogs(const QByteArray &data, int interval)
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

    qint16 tempDeci;
    if (tbits & 0x400) {
        tempDeci = qint16(tbits | 0xF800);
    } else {
        tempDeci = qint16(tbits);
    }

    float tempCIn = tempDeci / 10.0f;

    if (tempCIn > 100.0f) {
        tempCIn = tempCIn - 204.8f;
    }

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

    // The log payload is BINARY and can legitimately contain 0x3B (';') inside a
    // temperature record. SerialManager::readLogs() builds
    //   <log bytes> + ';' + <8 log-timestamp bytes>
    // so the separator is at a KNOWN position: right after the log bytes and before
    // the 8 timestamp bytes that were appended after it. Searching with indexOf(';')
    // found the first 0x3B inside the binary stream instead: on the 13.11.2026 SI-3K
    // session that truncated a 316-byte log to 42 bytes (21 of 157 records) and fed
    // garbage to the date decoder, producing "26.09.2016" and a 42-minute period.
    const int timestampLen = getLogTimestampEepromLength();
    const int sepIdx = raw.size() - 1 - timestampLen;
    if (sepIdx < 0 || raw.at(sepIdx) != ';') {
        Logger::logWarning(QString("decodeLogOffset: separator not at expected offset %1 "
                                   "(response %2 bytes, timestamp %3 bytes)")
                               .arg(sepIdx).arg(raw.size()).arg(timestampLen));
        return out;
    }

    QByteArray logs = raw.left(sepIdx);
    QByteArray dateTime = raw.mid(sepIdx + 1, timestampLen);

    auto [startDt, endDt] = parseLogStartEndTime(dateTime);
    if (!startDt.isValid() || !endDt.isValid()) return out;

    const int m = (logs.size() - byteOffset) / 2;
    if (m <= 0) return out;

    const int step = qMax(1, measureInterval);
    qint64 cursor = startDt.toSecsSinceEpoch();

    for (int i = 0; i < m; ++i) {
        quint8 b0 = quint8(logs[byteOffset + 2*i]);
        quint8 b1 = quint8(logs[byteOffset + 2*i + 1]);
        auto record = decodeRecord(b1, b0, lower, upper);
        record.timestamp = cursor;
        out.push_back(record);

        // SI-3K compresses runs: `amount` is how many measurements this record
        // represents. Timestamps must advance by amount*interval -- using the record
        // INDEX (i*interval) collapsed a 157-record / 331-point night into ~5 hours
        // and made all but the first point of every run overlap the next record.
        const int points = qMax(1, static_cast<int>(record.amount));
        cursor += qint64(60) * step * points;
    }

    Logger::logInfo(QString("SI3K log: %1 data bytes, %2 records, %3 points, interval %4 min, "
                            "%5 - %6 (device end %7)")
                        .arg(logs.size())
                        .arg(m)
                        .arg((cursor - startDt.toSecsSinceEpoch()) / (60 * step))
                        .arg(step)
                        .arg(startDt.toString("dd.MM.yyyy hh:mm"),
                             QDateTime::fromSecsSinceEpoch(cursor).toString("dd.MM.yyyy hh:mm"),
                             endDt.toString("dd.MM.yyyy hh:mm")));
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

QByteArray ProtocolSi3k::buildReadInspectionCommand() const
{
    return buildCommand(getReadInspectionCommand(), 0, 0);
}

QByteArray ProtocolSi3k::buildReadInspectionSizeCommand() const
{
    return buildCommand(getReadInspectionSizeCommand(), 0, 0);
}

int ProtocolSi3k::parseInspectionSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
}

QByteArray ProtocolSi3k::buildWriteInspectionCommand(uint8_t shift) const
{
    return buildCommand(getWriteInspectionCommand(), 0, getInspectionEepromStart() + shift);
}

QVector<std::pair<qint64, qint64>> ProtocolSi3k::parseInspectionDateTime(const QByteArray& data, qint64 logStartTime)
{
    QVector<std::pair<qint64, qint64>> result;
    int totalRecords = data.size() / 5;
    if (totalRecords == 0) return result;

    // unpackDateTime из parseLogStartEndTime
    auto unpackDateTime = [](quint32 pd) -> QDateTime {
        int day   =  pd        & 0x1F;
        int month = (pd >> 5)  & 0x0F;
        int year  = (pd >> 9)  & 0x7F;
        int hour  = (pd >> 16) & 0x1F;
        int min   = (pd >> 21) & 0x3F;
        return QDateTime(QDate(2000 + year, month, day), QTime(hour, min));
    };

    for (int i = 0; i < totalRecords; ++i) {
        QByteArray record = data.mid(i * 5, 5);
        std::swap(record[1], record[2]);
        std::swap(record[3], record[4]);

        uint8_t duration = static_cast<uint8_t>(record[0]);

        // Little-endian dword: record[1]=младший, record[4]=старший
        quint32 packedDt = static_cast<uint8_t>(record[1]) |
                           (static_cast<uint8_t>(record[2]) << 8) |
                           (static_cast<uint8_t>(record[3]) << 16) |
                           (static_cast<uint8_t>(record[4]) << 24);

        QDateTime startDt = unpackDateTime(packedDt);
        QDateTime endDt = startDt.addSecs(duration * 60);

        Logger::logInfo(QString("Inspection %1: packedDt=0x%2, start=%3, dur=%4 min")
                            .arg(i)
                            .arg(packedDt, 8, 16, QChar('0'))
                            .arg(startDt.toString("dd.MM.yyyy hh:mm"))
                            .arg(duration));

        result.append({startDt.toSecsSinceEpoch(), endDt.toSecsSinceEpoch()});
    }
    return result;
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
        quint32 num = qFromBigEndian<quint32>(
            reinterpret_cast<const uchar*>(data.constData()));
        // 102/212 build their serial number digit-by-digit from 6 raw bytes
        // (Protocol102/212::parseSerialNumber), so leading zeros are inherently
        // preserved there. si3k decodes a single 32-bit integer instead, which
        // silently drops any leading zeros (e.g. 1919 instead of the real 001919) --
        // pad to the same 6-digit width the other two models already produce.
        return QString("%1").arg(num, 6, 10, QChar('0'));
    }
    return QString();
}

QByteArray ProtocolSi3k::buildSaveSettingsCommand() const
{
    return buildCommand(getSaveSettingsCommand(), 0x00, 0x00);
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

    qint16 lowerRaw = 0;
    qint16 upperRaw = 0;
    switch(type) {
    case Sensors::TemperatureIn:
        lowerRaw = static_cast<qint16>(
            (static_cast<quint8>(data[0]) << 8) |
            static_cast<quint8>(data[1]));
        upperRaw = static_cast<qint16>(
            (static_cast<quint8>(data[2]) << 8) |
            static_cast<quint8>(data[3]));
    break;
    default:
        return {};
}



    int lower = lowerRaw / 10;
    int upper = upperRaw / 10;

    return {lower, upper};
}

QByteArray ProtocolSi3k::buildControlRangeCommands(int lower, int upper, int shift) const
{
    QByteArray commands;
    int16_t lowerRaw = lower * 10;
    int16_t upperRaw = upper * 10;
    const uint8_t baseAddr = getControlRangeEepromStart() + shift * 4;

    // lower: 2 байта
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>((lowerRaw >> 8) & 0xFF), baseAddr));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(lowerRaw & 0xFF), baseAddr + 1));
    // upper: 2 байта
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>((upperRaw >> 8) & 0xFF), baseAddr + 2));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(upperRaw & 0xFF), baseAddr + 3));

    return commands;
}

QByteArray ProtocolSi3k::buildWriteControlSettingsCommand(
    const std::map<Sensors::ReadingType, std::pair<int, int>> &ranges) const
{
    QByteArray commands;
    int shift = 0;
    for (const auto &[type, range] : ranges) {
        commands.append(buildControlRangeCommands(range.first, range.second, shift++));
    }
    commands.append(buildSaveSettingsCommand());
    return commands;
}

QByteArray ProtocolSi3k::buildSetBaudRateCommand(uint32_t baud)
{
    Q_UNUSED(baud)
    return QByteArray();
}
QByteArray ProtocolSi3k::buildResetBaudRateCommand() {
    return QByteArray();
}

bool ProtocolSi3k::parseBaudRateResponse(const QByteArray& data)
{
    Q_UNUSED(data)
    return false;
}

bool ProtocolSi3k::parseResetBaudRateResponse(const QByteArray& data)
{
    Q_UNUSED(data)
    return false;
}

float ProtocolSi3k::parseTemperatureHumidity(Sensors::ReadingType type, const QByteArray& data) const
{
    Q_UNUSED(type)
    Q_UNUSED(data)
    return -1;
}

uint8_t ProtocolSi3k::getControlFlagsEeprom() const
{
    return 0;
}

uint8_t ProtocolSi3k::getControlFlagsEepromLength() const
{
    return 0;
}

bool ProtocolSi3k::hasControlRange(Sensors::ReadingType range)
{
    if(range == Sensors::TemperatureIn || range == Sensors::TemperatureOut)
        return true;
    return false;
}

uint8_t ProtocolSi3k::parseControlFlags(const QByteArray &data) const
{
    Q_UNUSED(data)
    return 0;
}

QByteArray ProtocolSi3k::buildSetControlFlagsCommand(uint8_t flags) const
{
    Q_UNUSED(flags)
    return QByteArray();
}

QByteArray ProtocolSi3k::buildReadStateCommand() const
{
    return buildReadEepromCommand(2);
}

QByteArray ProtocolSi3k::buildReadPreStateCommand() const
{
    return buildReadEepromCommand(22);
}

uint8_t ProtocolSi3k::parseDeviceState(const QByteArray& data)
{
    if (data.isEmpty()) return 0;
    uint8_t rawByte = static_cast<uint8_t>(data.at(0));
    return (rawByte & 0xF0) >> 4;
}


uint8_t ProtocolSi3k::parseDevicePrevState(const QByteArray& data)
{
    if(data.isEmpty()) return 0;
    return static_cast<uint8_t>(data.at(0));
}

bool ProtocolSi3k::supportsControlFlags() const
{
    return false;
}

bool ProtocolSi3k::supportsControlRanges() const
{
    return true;
}

QByteArray ProtocolSi3k::buildGetTempHumidCommand() const
{
    return QByteArray();
}

// ==================== ТАБЛИЦА ДИАПАЗОНОВ ====================

QByteArray ProtocolSi3k::buildReadRangeTableTempsCommand() const
{
    QByteArray commands;
    const uint8_t count = getRangeTableCount();
    const uint8_t start = getRangeTableTempStart();
    for (int i = 0; i < count * 2; ++i) {
        commands.append(buildReadEepromCommand(start + i));
    }
    return commands;
}

QByteArray ProtocolSi3k::buildReadRangeTableTimesCommand() const
{
    QByteArray commands;
    const uint8_t count = getRangeTableCount();
    const uint8_t start = getRangeTableTimeStart();
    for (int i = 0; i < count * 2; ++i) {
        commands.append(buildReadEepromCommand(start + i));
    }
    return commands;
}

QByteArray ProtocolSi3k::buildReadRangeTableTypeCommand() const
{
    return buildReadEepromCommand(getRangeTableTypeAddr());
}

// protocols/si3k/protocolsi3k.cpp — parseRangeTable (15 строк)
QVector<TableIntervals::RangeTableEntry> ProtocolSi3k::parseRangeTable(
    const QByteArray &tempData,
    const QByteArray &timeData,
    uint8_t typeByte) const
{
    QVector<TableIntervals::RangeTableEntry> result;
    const int count = 6;

    if (tempData.size() < 12 || timeData.size() < 12) {
        Logger::logError("parseRangeTable: insufficient data");
        return result;
    }

    double temps[6] = {};
    for (int i = 0; i < count; ++i) {
        qint16 raw = (static_cast<quint8>(tempData[i * 2]) << 8)
        | static_cast<quint8>(tempData[i * 2 + 1]);
        if (raw & 0x8000) raw |= -65536;
        temps[i] = raw / 10.0;
    }

    int durations[6] = {};
    for (int i = 0; i < count; ++i) {
        qint16 raw = (static_cast<quint8>(timeData[i * 2]) << 8)
        | static_cast<quint8>(timeData[i * 2 + 1]);
        if (raw & 0x8000) raw |= -65536;
        durations[i] = raw;
    }

    auto boundary = [](double t) {
        TableIntervals::RangeTableEntry e;
        e.index = 404; e.temperature = t; e.allowedDuration = 404;
        e.isCumulative = false; e.displayTemperatureOnly = true; e.isNorm = false;
        return e;
    };
    auto data = [](int idx, int dur, bool cum) {
        TableIntervals::RangeTableEntry e;
        e.index = idx; e.temperature = 404; e.allowedDuration = dur;
        e.isCumulative = cum; e.displayTemperatureOnly = false; e.isNorm = false;
        return e;
    };
    auto norm = []() {
        TableIntervals::RangeTableEntry e;
        e.index = 0; e.temperature = 404; e.allowedDuration = 0;
        e.isCumulative = false; e.displayTemperatureOnly = false; e.isNorm = true;
        return e;
    };

    // 15 строк
    result.append(boundary(-40.0));                              // 0
    result.append(data(1, durations[0], (typeByte >> 0) & 1));  // 1
    result.append(boundary(temps[0]));                           // 2
    result.append(data(2, durations[1], (typeByte >> 1) & 1));  // 3
    result.append(boundary(temps[1]));                           // 4
    result.append(norm());                                       // 5
    result.append(boundary(temps[2]));                           // 6
    result.append(data(3, durations[2], (typeByte >> 2) & 1));  // 7
    result.append(boundary(temps[3]));                           // 8
    result.append(data(4, durations[3], (typeByte >> 3) & 1));  // 9
    result.append(boundary(temps[4]));                           // 10
    result.append(data(5, durations[4], (typeByte >> 4) & 1));  // 11
    result.append(boundary(temps[5]));                           // 12
    result.append(data(6, durations[5], (typeByte >> 5) & 1));  // 13
    result.append(boundary(70.0));                               // 14

    return result;
}

// protocols/si3k/protocolsi3k.cpp — buildWriteRangeTableCommand (из 15 строк)
QByteArray ProtocolSi3k::buildWriteRangeTableCommand(const QVector<TableIntervals::RangeTableEntry> &table) const
{
    if (table.size() != 15) {
        Logger::logError(QString("buildWriteRangeTableCommand: invalid table size %1").arg(table.size()));
        return QByteArray();
    }

    double temps[6] = {
        table[2].temperature, table[4].temperature,
        table[6].temperature, table[8].temperature,
        table[10].temperature, table[12].temperature
    };
    int durations[6] = {
        table[1].allowedDuration, table[3].allowedDuration,
        table[7].allowedDuration, table[9].allowedDuration,
        table[11].allowedDuration, table[13].allowedDuration
    };
    bool cumulative[6] = {
        table[1].isCumulative, table[3].isCumulative,
        table[7].isCumulative, table[9].isCumulative,
        table[11].isCumulative, table[13].isCumulative
    };

    QByteArray commands;
    const uint8_t tempStart = getRangeTableTempStart();
    const uint8_t timeStart = getRangeTableTimeStart();

    for (int i = 0; i < 6; ++i) {
        qint16 tempRaw = static_cast<qint16>(temps[i] * 10);
        commands.append(buildWriteEepromCommand(static_cast<uint8_t>((tempRaw >> 8) & 0xFF), tempStart + i * 2));
        commands.append(buildWriteEepromCommand(static_cast<uint8_t>(tempRaw & 0xFF), tempStart + i * 2 + 1));
    }
    for (int i = 0; i < 6; ++i) {
        qint16 timeRaw = static_cast<qint16>(durations[i]);
        commands.append(buildWriteEepromCommand(static_cast<uint8_t>((timeRaw >> 8) & 0xFF), timeStart + i * 2));
        commands.append(buildWriteEepromCommand(static_cast<uint8_t>(timeRaw & 0xFF), timeStart + i * 2 + 1));
    }

    uint8_t typeByte = 0;
    for (int i = 0; i < 6; ++i) {
        if (cumulative[i]) typeByte |= (1 << i);
    }

    Logger::logInfo(QString("Writing temps: %1 %2 %3 %4 %5 %6")
                        .arg(temps[0]).arg(temps[1]).arg(temps[2]).arg(temps[3]).arg(temps[4]).arg(temps[5]));
    Logger::logInfo(QString("Writing durations: %1 %2 %3 %4 %5 %6")
                        .arg(durations[0]).arg(durations[1]).arg(durations[2]).arg(durations[3]).arg(durations[4]).arg(durations[5]));
    Logger::logInfo(QString("Writing typeByte: 0x%1").arg(typeByte, 2, 16, QChar('0')));

    commands.append(buildWriteEepromCommand(typeByte, getRangeTableTypeAddr()));
    return commands;
}


// ==================== СЧЁТЧИКИ НАРУШЕНИЙ ====================

QByteArray ProtocolSi3k::buildReadViolationCountersCommand() const
{
    QByteArray commands;
    // Six DATA ranges (not getRangeTableCount(), which is the 15-row display table
    // including boundary/norm rows): 6 ranges x 2 bytes = 12 counter bytes.
    constexpr uint8_t count = 6;
    const uint8_t start = getViolationCountersEepromStart();
    for (int i = 0; i < count * 2; ++i) {
        commands.append(buildReadEepromCommand(start + i));
    }
    return commands;
}

QByteArray ProtocolSi3k::buildReadTotalTimeCommand() const
{
    return buildCommand(getTotalTimeReadCommand(), 0, 0);
}

QVector<TableViolations::ViolationCounters> ProtocolSi3k::parseViolationCounters(
    const QByteArray &violationData,
    const QByteArray &totalTimeData) const
{
    QVector<TableViolations::ViolationCounters> result;
    // 6 counters, NOT the 15 display rows. Using getRangeTableCount() here also made
    // the fixed-size violations[6]/totals[6] arrays overflow for count=15.
    constexpr int count = 6;

    if (violationData.size() < count * 2 || totalTimeData.size() < count * 2) {
        Logger::logError("parseViolationCounters: insufficient data");
        return result;
    }
    Logger::logInfo(QString("Violation raw: %1").arg(QString(violationData.toHex(' '))));
    Logger::logInfo(QString("TotalTime raw: %1").arg(QString(totalTimeData.toHex(' '))));

    // Парсим 6 значений
    int violations[6] {};
    int totals[6] {};
    for (int i = 0; i < count; ++i) {
        quint16 raw = static_cast<quint8>(violationData[i * 2]) |
                      (static_cast<quint8>(violationData[i * 2 + 1]) << 8);
        violations[i] = ((raw & 0xFF) << 8) | (raw >> 8);

        raw = static_cast<quint8>(totalTimeData[i * 2]) |
              (static_cast<quint8>(totalTimeData[i * 2 + 1]) << 8);
        totals[i] = ((raw & 0xFF) << 8) | (raw >> 8);
    }

    auto boundary = []() {
        TableViolations::ViolationCounters e;
        e.violationMinutes = 404;
        e.totalMinutes = 404;
        return e;
    };
    auto data = [](int viol, int total) {
        TableViolations::ViolationCounters e;
        e.violationMinutes = viol;
        e.totalMinutes = total;
        return e;
    };
    auto norm = []() {
        TableViolations::ViolationCounters e;
        e.violationMinutes = 404;
        e.totalMinutes = 404;
        return e;
    };

    result.append(boundary());
    result.append(boundary());           // [0]  мин. рабочая
    result.append(data(violations[0], totals[0]));  // [1]  диапазон 1
    result.append(boundary());           // [2]  граница 1
    result.append(data(violations[1], totals[1]));  // [3]  диапазон 2
    result.append(boundary());           // [4]  граница 2
    result.append(data(404, 404));       // [5]  НОРМА (нет нарушений)
    result.append(boundary());           // [6]  граница 3
    result.append(data(violations[2], totals[2]));  // [7]  диапазон 3
    result.append(boundary());           // [8]  граница 4
    result.append(data(violations[3], totals[3]));  // [9]  диапазон 4
    result.append(boundary());           // [10] граница 5
    result.append(data(violations[4], totals[4]));  // [11] диапазон 5
    result.append(boundary());           // [12] граница 6
    result.append(data(violations[5], totals[5]));  // [13] диапазон 6
    result.append(boundary());

    return result;
}