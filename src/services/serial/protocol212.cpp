#include "protocol212.h"
#include <QDebug>

Protocol212::Protocol212(QObject *parent)
    : AbstractSerialProtocol(parent)
{
}

uint8_t Protocol212::calculateChecksum(uint8_t cmd, uint8_t data1, uint8_t data2) const
{
    return static_cast<uint8_t>((cmd + data1 + data2) & 0xFF);
}

QByteArray Protocol212::buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const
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

bool Protocol212::isValidHandshakeResponse(const QByteArray &response) const
{
    if (response.size() < 3) return false;

    QByteArray deviceName = response.left(3);
    return response.left(3) == "212";
        // return (response.size() >= 3 &&
        //     static_cast<uint8_t>(response[0]) == 2 &&
        //     static_cast<uint8_t>(response[1]) == 1 &&
        //     static_cast<uint8_t>(response[2]) == 2);
}

QByteArray Protocol212::buildHandshakeCommand() const {
    return buildCommand(getHandshakeCommand(), 0, 0);
}

bool Protocol212::parseForError(const QByteArray& response) const {
    return false;
}

QString Protocol212::parseDeviceType(const QByteArray &response) const
{
    Q_UNUSED(response)
    return "212";
}

QByteArray Protocol212::encodeDateTime(const QDateTime &dateTime) const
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

QDateTime Protocol212::decodeDateTime(const QByteArray &data) const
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

QByteArray Protocol212::buildSetDateTimeCommands(const QDateTime &dt) const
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

QByteArray Protocol212::buildReadEepromCommand(uint8_t shift) const
{
    return buildCommand(getReadEepromCommand(), 0, shift);
}

QByteArray Protocol212::buildReadLogTimestampCommand(uint8_t shift) const  {
    return QByteArray();
}

QByteArray Protocol212::buildReadFirmwareCommand(uint8_t shift) {
    return buildCommand(getReadFirmwareCommand(), 0, getFirmwareEepromStart() + shift);
}

QByteArray Protocol212::buildReadSerialNumberCommand(uint8_t shift) {
    return buildCommand(getReadSerialNumberCommand(), 0, getSerialNumberEepromStart() + shift);
}

QByteArray Protocol212::buildWriteEepromCommand(uint8_t value, uint8_t shift) const
{
    return buildCommand(getWriteEepromCommand(), value, shift);
}

QByteArray Protocol212::buildReadLogsCommand() const
{
    return buildCommand(getReadLogsCommand(), 0, 0);
}

QByteArray Protocol212::buildReadLogSizeCommand() const
{
    return buildCommand(getReadLogSizeCommand(), 0, 0);
}

QByteArray Protocol212::buildReadMeasureIntervalCommand() const {
    return QByteArray();
}

QByteArray Protocol212::buildReadStartDelayCommand() const {
    return QByteArray();
}

ProcessedLogBatch Protocol212::parseLogs(const QByteArray &data, int interval)
{
    Q_UNUSED(interval);

    QVector<Data::LogPoint> logPoints;

    if (data.isEmpty() || data.size() < 27) { // Минимальный размер: заголовок (21 + 16 бит) + хотя бы одна запись (6 байт)
        return {};
    }

    // --- Извлечение базовой временной метки из заголовка блока ---
    uint8_t from = 21;

    // Копируем, так как selectBits модифицирует startBit
    uint8_t startBit = from;
    uint16_t DaysAfter2015 = selectBits(const_cast<QByteArray&>(data), startBit, 16, 0);
    uint16_t Minutes = selectBits(const_cast<QByteArray&>(data), startBit, 11, 0);

    // Базовая дата: 01.01.2015
    QDate baseDate(2015, 1, 1);
    QDate blockDate = baseDate.addDays(DaysAfter2015);

    // Базовое время
    QTime baseTime(0, 0, 0);
    QTime blockTime = baseTime.addSecs(Minutes * 60);

    // Время первой точки данных (на 1 минуту больше базового)
    QTime pointTime = blockTime.addSecs(60);
    QDateTime pointDateTime(blockDate, pointTime);

    // --- Парсинг записей данных ---
    for (int i = 0; i <= data.size() - 6; i += 6) {
        // Cast to uint8_t before shifting -- data[i] is signed char; for a byte with
        // the high bit set, shifting the *signed* (sign-extending) value instead of
        // the unsigned one would fill flags' high nibble with 1s instead of 0s.
        // Currently a no-op in practice (flag1..flag4 below only ever test bits 0-3,
        // which the shift populates identically either way), but matches
        // Protocol102::parseLogs()'s already-correct pattern (protocol102.cpp) and
        // removes the discrepancy found while auditing this function. See
        // docs/claude/windows-epoch-forensics.md.
        uint8_t flags = static_cast<uint8_t>(data[i]) >> 4;
        bool flag1 = flags & 0x01;  // Запись данных
        bool flag2 = flags & 0x02;  // Служебная запись
        bool flag3 = flags & 0x04;
        bool flag4 = flags & 0x08;

        // Пропускаем служебные записи
        if (flag2 || flag3 || flag4) {
            continue;
        }

        // Обрабатываем только записи с флагом данных
        if (!flag1) {
            continue;
        }

        Data::LogPoint point;
        point.interpolated = false;
        point.invalid = false;

        // Извлечение битовых полей из 6-байтовой записи
        uint8_t bitPos = 4;  // Начинаем после флагов (4 бита)
        // is the device controlling temperature/humidity ranges?
        // UNUSED, checking the control status is moved to the serial manager class
        bool rangeControl = selectBits(const_cast<QByteArray&>(data), bitPos, 1, i);
        bitPos++;

        // Биты 5-15: внешняя температура (11 бит)
        int16_t tempOutRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 11, i);

        // Обработка отрицательных значений
        if (tempOutRaw > 1023) {
            tempOutRaw |= 0xF800;  // Устанавливаем старшие 5 бит для отрицательного числа
        }

        // Биты 16-25: внешняя влажность (10 бит)
        uint16_t humidOutRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 10, i);

        // Биты 26-36: внутренняя температура (11 бит)
        int16_t tempInRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 11, i);

        if (tempInRaw > 1023) {
            tempInRaw |= 0xF800;
        }

        // Биты 37-46: внутренняя влажность (10 бит)
        uint16_t humidInRaw = selectBits(const_cast<QByteArray&>(data), bitPos, 10, i);

        // Заполнение структуры
        point.tempCOut = static_cast<float>(tempOutRaw) / 10.0f;
        point.humidityOut = static_cast<float>(humidOutRaw) / 10.0f;
        point.tempCIn = static_cast<float>(tempInRaw) / 10.0f;
        point.humidityIn = static_cast<float>(humidInRaw) / 10.0f;
        point.amount = 1;  // Одна запись

        // Временная метка
        point.timestamp = static_cast<quint64>(pointDateTime.toSecsSinceEpoch());

        logPoints.append(point);

        // Следующая точка будет через 60 секунд
        pointDateTime = pointDateTime.addSecs(60);
    }

    return logPoints;
}


uint8_t Protocol212::bcdToByte(uint8_t value)
{
    uint8_t higher= (value >> 4) & 0x0F;
    uint8_t lower = value & 0x0F;
    return higher * 10 + lower;
}

//convert byte value to the bcd data format, 20(dec) = 0x20(hex)
uint8_t Protocol212::byteToBcd(uint8_t value)
{
    uint8_t bcdhigh = 0;

    while (value >= 10) {
        bcdhigh++;
        value -= 10;
    }
    return static_cast<uint8_t>(static_cast<uint8_t>(bcdhigh << 4) | value);
}

uint32_t Protocol212::parseLogSize(const QByteArray &data) const
{
    if (data.size() >= 4) {
        return static_cast<uint8_t>(data[0]) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[1])) << 8) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[2])) << 16) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[3])) << 24);
    }
    return 0;
}

std::pair<QDateTime, QDateTime> Protocol212::parseLogStartEndTime(const QByteArray& data)
{
    Q_UNUSED(data);
    return {};
}

QByteArray Protocol212::buildReadInspectionCommand() const
{
    return buildCommand(getReadInspectionCommand(), 0, 0);
}

QByteArray Protocol212::buildReadInspectionSizeCommand() const
{
    return buildCommand(getReadInspectionSizeCommand(), 0, 0);
}

int Protocol212::parseInspectionSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
}

QByteArray Protocol212::buildWriteInspectionCommand(uint8_t shift) const {
    return buildCommand(getWriteInspectionCommand(), 0, getInspectionEepromStart() + shift);
}

QVector<std::pair<qint64, qint64>> Protocol212::parseInspectionDateTime(const QByteArray& data, qint64 startTime) {
    QString year = QString::number(bcdToByte(data[28]))
                 + QString::number(bcdToByte(data[29])); // millenia + decades and years, e.g. 2000 + 26
    QString month = QString::number(bcdToByte(data[30]));
    QString day = QString::number(bcdToByte(data[31]));
    QDate InspectionDate(year.toInt(), month.toInt(), day.toInt());
    if(!InspectionDate.isValid() || InspectionDate.isNull())
        return {};
    return {};
}

QString Protocol212::parseFirmwareVersion(const QByteArray &data) const
{
    QString version;
    for (char c : data) {
        version += QString::number(static_cast<uint8_t>(c));
    }
    return version;
}

QString Protocol212::parseSerialNumber(const QByteArray &data) const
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

int Protocol212::parseTimezone(const QByteArray &data) const
{
    Q_UNUSED(data);
    return 0;
}

QByteArray Protocol212::encodeTimezone(int timezone) const
{
    Q_UNUSED(timezone);
    return QByteArray();
}

// protocol212.cpp

std::pair<int, int> Protocol212::parseControlRange(Sensors::ReadingType type, const QByteArray &data) const
{
    if (data.size() < 8) {
        qWarning() << "Protocol212::parseControlRangeByType: insufficient data" << data.size();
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
        qWarning() << "Protocol212::parseControlRangeByType: unknown type" << static_cast<int>(type);
        return {0, 0};
    }
}

QByteArray Protocol212::buildControlRangeReadCommand() const {
    return buildCommand(getReadControlRangeCommand(), 8, getControlRangeEepromStart());
}

uint8_t Protocol212::getControlFlagsEeprom() const
{
    return 0;
}

uint8_t Protocol212::getControlFlagsEepromLength() const
{
    return 0;
}

uint8_t Protocol212::parseControlFlags(const QByteArray &data) const
{
    Q_UNUSED(data);
    return 0;
}

bool Protocol212::hasControlRange(Sensors::ReadingType range) {
    // Was missing "range ==" before Sensors::HumidityOut, so the last operand was
    // just the (non-zero, always-truthy) enum constant itself -- the whole
    // condition was unconditionally true for every input, not just these four
    // types. Currently harmless in practice (every call site only ever queries
    // these same four types, which 212 genuinely supports), but not correct, and
    // would silently misreport for any other ReadingType (e.g. Sensors::Flags) if
    // ever queried. Found while auditing control-range read/write correctness.
    if(range == Sensors::TemperatureIn || range == Sensors::TemperatureOut
        || range == Sensors::HumidityIn || range == Sensors::HumidityOut)
        return true;
    else
        return false;
}

QByteArray Protocol212::buildWriteControlSettingsCommand(
    const std::map<Sensors::ReadingType, std::pair<int, int>> &ranges) const
{
    QByteArray commands;
    // The EEPROM layout is fixed by sensor, not by iteration order: 0x44/0x45 =
    // internal temperature, 0x46/0x47 = external temperature, 0x48/0x49 = internal
    // humidity, 0x4A/0x4B = external humidity (reference tool FSTool's
    // writeControlSettings()). The previous shift++ over a std::map assigned offsets
    // by iteration position, so any missing/disabled channel shifted every following
    // one onto the wrong sensor -- which is exactly how a report could show ranges
    // the device never had (complaint R11).
    auto shiftForType = [](Sensors::ReadingType type) -> int {
        switch (type) {
        case Sensors::TemperatureIn: return 0;
        case Sensors::TemperatureOut: return 1;
        case Sensors::HumidityIn: return 2;
        case Sensors::HumidityOut: return 3;
        default: return -1;
        }
    };
    for (const auto &[type, range] : ranges) {
        const int shift = shiftForType(type);
        if (shift < 0)
            continue;
        commands.append(buildControlRangeCommands(range.first, range.second, shift));
    }
    commands.append(buildSaveSettingsCommand());
    return commands;
}



QByteArray Protocol212::buildSetControlFlagsCommand(uint8_t flags) const
{
    Q_UNUSED(flags);
    qWarning() << "Protocol212::buildSetControlFlagsCommand: not supported";
    return QByteArray();
}

QByteArray Protocol212::buildControlRangeCommands(int lower, int upper, int shift) const
{
    QByteArray commands;
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(lower), getControlRangeEepromStart() + shift * 2));
    commands.append(buildWriteEepromCommand(static_cast<uint8_t>(upper), getControlRangeEepromStart() + shift * 2 + 1));
    return commands;
}

QByteArray Protocol212::buildSetBaudRateCommand(uint32_t baud) {
    if(baud < 9600 || baud > 115200)
        return QByteArray();
    int q = baud / 100;
    uint8_t arg1 = static_cast<uint8_t>(q / 100);
    uint8_t arg2 = static_cast<uint8_t>(q % 100);
    return buildCommand(230, arg1, arg2);
}

QByteArray Protocol212::buildResetBaudRateCommand() {
    // FIX applied without direct 212 hardware evidence (customer reported "212 not
    // re-detected on repeated connect" -- symptom matches a known, already-fixed class
    // of bug on 102, see below). Was: buildCommand(0x3C, 0x00, 0x60) -- a separate
    // command from the set-baud command's 230. That 0x3C command was confirmed, via
    // real hardware logs, to never be acknowledged by a 102 device (every reset
    // attempt across multiple real sessions came back "no response"/"rejected", while
    // switching TO 115200 via command 230 always succeeded) -- see
    // Protocol102::buildResetBaudRateCommand() and docs/claude/task-state.md ("Round
    // 3"). That fix explicitly left Protocol212/ProtocolSi3k on the untested 0x3C path
    // "no log evidence of failure at the time" -- this customer report is exactly that
    // evidence, for 212. FSTool's reference implementation has no separate reset
    // command for any model -- it reuses the same 230 command for both directions,
    // just with 9600 encoded in the data bytes instead of 115200. Matching that here.
    // If this doesn't resolve the customer's report, revert to buildCommand(0x3C,
    // 0x00, 0x60) + the old parseResetBaudRateResponse() below (kept in git history)
    // -- do not assume this fix is correct without confirmation from the field.
    return buildSetBaudRateCommand(9600);
}

bool Protocol212::parseBaudRateResponse(const QByteArray& data) {
    if(data.contains(static_cast<char>(230)))
        return true;
    return false;
}

bool Protocol212::parseResetBaudRateResponse(const QByteArray& data) {
    // buildResetBaudRateCommand() now reuses command 230, same ack byte as the
    // set-baud-rate command. See the fix note on buildResetBaudRateCommand() above.
    return parseBaudRateResponse(data);
}


QByteArray Protocol212::buildSaveSettingsCommand() const
{
    return buildCommand(getSaveSettingsCommand(), 0x00, 0x00);
}


// uint8_t Protocol212::getSensorSelectEeprom() const
// {
//     return 0;
// }

// bool Protocol212::parseSensorSelect(const QByteArray &data) const
// {
//     Q_UNUSED(data);
//     return true;
// }

// QByteArray Protocol212::buildSetSensorSelectCommand(bool useInner) const
// {
//     Q_UNUSED(useInner);
//     qWarning() << "Protocol212::buildSetSensorSelectCommand: not supported";
//     return QByteArray();
// }

bool Protocol212::supportsControlFlags() const
{
    return false;
}

bool Protocol212::supportsControlRanges() const
{
    return true;
}

float Protocol212::parseTemperatureHumidity(Sensors::ReadingType type, const QByteArray& data) const
{
    float result = 0;
    if (data.size() >= 8) {
        switch(type) {
        case Sensors::TemperatureIn:
            result = (static_cast<uint16_t>(static_cast<uint8_t>(data[0]) << 8))
                       | static_cast<uint8_t>(data[1]);
            break;
        case Sensors::TemperatureOut:
            result = (static_cast<uint16_t>(static_cast<uint8_t>(data[2]) << 8))
                       | static_cast<uint8_t>(data[3]);
            break;
        case Sensors::HumidityIn:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[4]) << 8))
                           | static_cast<uint8_t>(data[5]);
        break;
        case Sensors::HumidityOut:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[6]) << 8))
                           | static_cast<uint8_t>(data[7]);
        break;
        case Sensors::Flags:
        break;
    }
    }
    return result * 0.1;

}

QByteArray Protocol212::buildGetTempHumidCommand() const {
    return buildCommand(getReadTempHumidCommand(), 0, 0);
}



QByteArray Protocol212::buildReadStateCommand() const {
    return QByteArray();
}

QByteArray Protocol212::buildReadPreStateCommand() const {
    return QByteArray();
}

uint8_t Protocol212::parseDeviceState(const QByteArray& data) {
    return 10;
}

uint8_t Protocol212::parseDevicePrevState(const QByteArray& data) {
    return 10;
}
