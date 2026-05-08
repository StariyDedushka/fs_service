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
    return buildCommand(getLogTimestampEepromStart(), 0, 0);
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


QVector<Data::LogPoint> Protocol212::parseLogs(const QByteArray &data, int interval)
{
    Q_UNUSED(interval);

    QVector<Data::LogPoint> logPoints;

    if (data.isEmpty() || data.size() < 27) { // Минимальный размер: заголовок (21 + 16 бит) + хотя бы одна запись (6 байт)
        return logPoints;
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
        uint8_t flags = data[i] >> 4;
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
       qDebug() << "Point" << logPoints.size() << "time:" << QDateTime::fromSecsSinceEpoch(point.timestamp).toString("hh:mm:ss");
        qDebug() << "tempIn: " << point.tempCIn << "\nhumidityIn: " << point.humidityIn;

        // Следующая точка будет через 60 секунд
        pointDateTime = pointDateTime.addSecs(60);
    }

    return logPoints;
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

QByteArray Protocol212::buildReadInspectionsCommand() const
{
    return buildCommand(getReadInspectionsCommand(), 0, 0);
}

QByteArray Protocol212::buildReadInspectionsSizeCommand() const
{
    return buildCommand(getReadInspectionsSizeCommand(), 0, 0);
}

int Protocol212::parseInspectionsSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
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

QByteArray Protocol212::buildControlRangeReadCommand(uint8_t shift) const {
    Q_UNUSED(shift)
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

QByteArray Protocol212::buildSetControlFlagsCommand(uint8_t flags) const
{
    Q_UNUSED(flags);
    qWarning() << "Protocol212::buildSetControlFlagsCommand: not supported";
    return QByteArray();
}

QByteArray Protocol212::buildControlRangeCommands(int lower, int upper) const
{
    Q_UNUSED(lower);
    Q_UNUSED(upper);
    qWarning() << "Protocol212::buildControlRangeCommands: not supported, use buildControlRanges8Commands";
    return QByteArray();
}

QByteArray Protocol212::buildControlRanges8Commands(int inTempLower, int inTempUpper,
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

void Protocol212::parseControlRanges8(const QByteArray &data,
                                      int &inTempLower, int &inTempUpper,
                                      int &outTempLower, int &outTempUpper,
                                      int &inHumidLower, int &inHumidUpper,
                                      int &outHumidLower, int &outHumidUpper) const
{
    if (data.size() < 8) {
        qWarning() << "Protocol212::parseControlRanges8: insufficient data size" << data.size();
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

    qDebug() << "Protocol212::parseControlRanges8:"
             << "inT" << inTempLower << inTempUpper
             << "outT" << outTempLower << outTempUpper
             << "inH" << inHumidLower << inHumidUpper
             << "outH" << outHumidLower << outHumidUpper;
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

void Protocol212::parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const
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