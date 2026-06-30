#include "protocol102.h"
#include "serialmanager.h"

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

    QByteArray deviceName = response.left(3);
    return (response.size() >= 3 &&
            static_cast<uint8_t>(response[0]) == 1 &&
            static_cast<uint8_t>(response[1]) == 0 &&
            static_cast<uint8_t>(response[2]) == 2);
}

QString Protocol102::parseDeviceType(const QByteArray &response) const
{
    Q_UNUSED(response)
    return "102";
}

QByteArray Protocol102::encodeDateTime(const QDateTime &dateTime) const
{
    QByteArray result;

    result.append(static_cast<char>(dateTime.time().hour()));
    result.append(static_cast<char>(dateTime.time().minute()));
    result.append(static_cast<char>(dateTime.date().day()));
    result.append(static_cast<char>(dateTime.date().month()));
    result.append(static_cast<char>(dateTime.date().year() % 100));
    return result;
}

QDateTime Protocol102::decodeDateTime(const QByteArray &data) const
{
    if (data.size() < 5) return QDateTime();
    QDateTime dt;
    dt.setTime(QTime(static_cast<uint8_t>(data[0]), static_cast<uint8_t>(data[1]), 0));
    dt.setDate(QDate(2000 + static_cast<uint8_t>(data[4]),
                     static_cast<uint8_t>(data[3]),
                     static_cast<uint8_t>(data[2])));
    return dt;
}

QByteArray Protocol102::buildSetDateTimeCommands(const QDateTime &dt) const
{
    QByteArray encoded = encodeDateTime(dt);
    QByteArray commands;

    if (encoded.size() >= 5) {
        commands.append(buildCommand(getWriteDateTimeCommand(),
                                     static_cast<uint8_t>(encoded[0]),
                                     static_cast<uint8_t>(encoded[1])));
        commands.append(buildCommand(0x28, static_cast<uint8_t>(encoded[4]), 0));
        commands.append(buildCommand(0x29, static_cast<uint8_t>(encoded[3]),
                                     static_cast<uint8_t>(encoded[2])));
    }
    return commands;
}

QByteArray Protocol102::buildReadEepromCommand(uint8_t shift) const
{
    return buildCommand(getReadEepromCommand(), 0, shift);
}

QByteArray Protocol102::buildReadLogTimestampCommand(uint8_t shift) const  {
    return QByteArray();
}

QByteArray Protocol102::buildReadSerialNumberCommand(uint8_t shift) {
    return buildCommand(getReadSerialNumberCommand(), 0, shift);
}

QByteArray Protocol102::buildReadFirmwareCommand(uint8_t shift) {
    return buildCommand(getReadFirmwareCommand(), 0, shift);
}

QByteArray Protocol102::buildWriteEepromCommand(uint8_t value, uint8_t shift) const
{
    return buildCommand(getWriteEepromCommand(), value, shift);
}

QByteArray Protocol102::buildReadLogsCommand() const
{
    return buildCommand(getReadLogsCommand(), 0, 0);
}

QByteArray Protocol102::buildReadLogSizeCommand() const
{
    return buildCommand(getReadLogSizeCommand(), 0, 0);
}

QByteArray Protocol102::buildReadMeasureIntervalCommand() const {
    return QByteArray();
}

QByteArray Protocol102::buildReadStartDelayCommand() const {
    return QByteArray();
}

QByteArray Protocol102::buildGetTempHumidCommand() const {
    return buildCommand(getReadTempHumidCommand(), 0, 0);
}

QVector<Data::LogPoint> Protocol102::parseLogs(const QByteArray &data, int interval)
{
    QVector<Data::LogPoint> logs;
    Q_UNUSED(data)
    return logs;
}

uint32_t Protocol102::parseLogSize(const QByteArray &data) const
{
    if (data.size() >= 4) {
        return static_cast<uint8_t>(data[0]) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[1])) << 8) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[2])) << 16) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[3])) << 24);
    }
    return 0;
}


// ==================== ОСТАЛЬНЫЕ МЕТОДЫ 1XX ====================

QByteArray Protocol102::buildReadVerificationCommand() const
{
    return buildCommand(getReadVerificationCommand(), 0, 0);
}


QByteArray Protocol102::buildWriteVerificationCommand(uint8_t shift) const {
    return buildCommand(getWriteVerificationCommand(), 0, getVerificationEepromStart() + shift);
}

QDate Protocol102::parseVerificationDate(const QByteArray& data) {
    QString year = QString::number(bcdToByte(data[28]))
                 + QString::number(bcdToByte(data[29])); // millenia + decades and years, e.g. 2000 + 26
    QString month = QString::number(bcdToByte(data[30]));
    QString day = QString::number(bcdToByte(data[31]));
    QDate verificationDate(year.toInt(), month.toInt(), day.toInt());
    if(!verificationDate.isValid() || verificationDate.isNull())
        return QDate();
    return verificationDate;
}

QByteArray Protocol102::buildReadVerificationSizeCommand() const
{
    return buildCommand(getReadVerificationSizeCommand(), 0, 0);
}

int Protocol102::parseVerificationSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
}

QString Protocol102::parseFirmwareVersion(const QByteArray &data) const
{
    QString version;
    for (char c : data) {
        version += QString::number(static_cast<uint8_t>(c));
    }
    return version;
}

QString Protocol102::parseSerialNumber(const QByteArray &data) const
{
    QString sn;
    for (char c : data) {
        sn += QString::number(static_cast<uint8_t>(c));
    }
    return sn;
}


int Protocol102::parseTimezone(const QByteArray &data) const
{
    Q_UNUSED(data)
    return 0;
}

QByteArray Protocol102::encodeTimezone(int timezone) const
{
    Q_UNUSED(timezone)
    return QByteArray();
}

std::pair<QDateTime, QDateTime> Protocol102::parseLogStartEndTime(const QByteArray& data)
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
    Logger::logInfo(QString("Log start from device: %1").arg(startDt.toString()));
    Logger::logInfo(QString("Log end from device: %1").arg(endDt.toString()));
    return {startDt, endDt};
}

QByteArray Protocol102::buildControlRangeReadCommand(uint8_t shift) const {
    Q_UNUSED(shift)
    return buildCommand(getReadControlRangeCommand(), getControlRangeEepromLength(), getControlRangeEepromStart());
}

std::pair<int, int> Protocol102::parseControlRange(Sensors::ReadingType type, const QByteArray &data) const
{
    if (data.size() < 2) {
        qWarning() << "Protocol102::parseControlRange: not enough data" << data.size();
        return {0, 0};
    }

    uint8_t flags = static_cast<uint8_t>(data[1]);

    const uint8_t tempArray[]{0, 2, 8, 15, 25, 30};
    const uint8_t humidArray[]{0, 20, 30, 50, 65, 80};

    // Парсим флаги в массив bool (индексы 1..8)
    bool settings[9] = {false};
    int count = 0;
    for (int it = 1; it <= 128; it <<= 1) {
        ++count;
        settings[count] = (flags & it) != 0;
    }

    if (type == Sensors::TemperatureIn) {
        int startTemp = 0;
        int endTemp = 0;
        for (int it = 1; it <= 4; ++it) {
            if (settings[it]) {
                if (startTemp == 0) {
                    startTemp = it;
                }
                endTemp = it;  // сохраняем последний индекс
            }
        }

        int lower = (startTemp > 0) ? tempArray[startTemp] : 0;
        int upper = (endTemp > 0) ? tempArray[endTemp + 1] : 0;  // +1 для верхней границы

        qDebug() << "Protocol102::parseControlRange temperature:" << lower << ".." << upper;
        return {lower, upper};
    }
    else if (type == Sensors::HumidityIn || type == Sensors::HumidityOut) {
        int startHumid = 0;
        int endHumid = 0;
        for (int it = 5; it <= 8; ++it) {
            if (settings[it]) {
                if (startHumid == 0) {
                    startHumid = it - 4;
                }
                endHumid = it - 4;  // сохраняем последний индекс
            }
        }

        int lower = (startHumid > 0) ? humidArray[startHumid] : 0;
        int upper = (endHumid > 0) ? humidArray[endHumid + 1] : 0;  // +1 для верхней границы

        qDebug() << "Protocol102::parseControlRange humidity:" << lower << ".." << upper;
        return {lower, upper};
    }

    qWarning() << "Protocol102::parseControlRange: unknown sensor type" << static_cast<int>(type);
    return {0, 0};
}

QByteArray Protocol102::buildControlRangeCommands(int lower, int upper, int shift) const
{
    Q_UNUSED(lower)
    return buildWriteEepromCommand(static_cast<uint8_t>(upper), getControlRangeEepromStart());
}

QByteArray Protocol102::buildSaveSettingsCommand() const
{
    return buildCommand(getSaveSettingsCommand(), 0x00, 0x00);
}

float Protocol102::parseTemperatureHumidity(Sensors::ReadingType type, const QByteArray& data) const
{
    float result = 0;
    if (data.size() < 8)
        return 0;
    switch(type) {
    case Sensors::TemperatureIn:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[0]) << 8));
        break;
    case Sensors::TemperatureOut:
        result = (static_cast<uint16_t>(static_cast<uint8_t>(data[2]) << 8));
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
    return result;

}


// ==================== CONTROL FLAGS ====================
uint8_t Protocol102::getControlFlagsEeprom() const
{
    return 0x18;
}

uint8_t Protocol102::getControlFlagsEepromLength() const
{
    return 1;
}

uint8_t Protocol102::parseControlFlags(const QByteArray &data) const
{
    if (data.isEmpty()) {
        qWarning() << "Protocol102::parseControlFlags: empty data";
        return 0;
    }
    return static_cast<uint8_t>(data[0]);
}

QByteArray Protocol102::buildSetControlFlagsCommand(uint8_t flags) const
{
    return buildWriteEepromCommand(flags, getControlFlagsEeprom());
}

bool Protocol102::hasControlRange(Sensors::ReadingType range) {
    if(range == Sensors::TemperatureIn || range == Sensors::TemperatureOut)
        return true;
    else
        return false;
}

QByteArray Protocol102::buildWriteControlSettingsCommand(
    const std::map<Sensors::ReadingType, std::pair<int, int>> &ranges) const
{
    // Конвертируем диапазоны во флаги
    uint8_t flags = rangesToFlags(ranges);

    // Создаем команду записи флагов
    QByteArray commands;
    commands.append(buildSetControlFlagsCommand(flags));
    commands.append(buildSaveSettingsCommand());

    return commands;
}

QByteArray Protocol102::buildSetBaudRateCommand(uint32_t baud) {
    if(baud < 9600 || baud > 115200)
        return QByteArray();
    int q = baud / 100;
    uint8_t arg1 = static_cast<uint8_t>(q / 100);
    uint8_t arg2 = static_cast<uint8_t>(q % 100);
    return buildCommand(230, arg1, arg2);
}

bool Protocol102::parseBaudRateResponse(const QByteArray& data) {
    if(data.contains(static_cast<char>(230)))
        return true;
    return false;
    return false;
}


uint8_t Protocol102::rangesToFlags(
    const std::map<Sensors::ReadingType, std::pair<int, int>> &ranges) const
{
    // Предопределенные границы как в оригинальном createButtonsMaskByte
    const uint8_t tempBoundaries[] = {0, 2, 8, 15, 25, 30};
    const uint8_t humidBoundaries[] = {0, 20, 30, 50, 65, 80};

    uint8_t flags = 0;

    // Обработка температуры (биты 0-3)
    auto tempIt = ranges.find(Sensors::TemperatureIn);
    if (tempIt != ranges.end()) {
        int lower = tempIt->second.first;
        int upper = tempIt->second.second;

        // Находим пересечение с границами
        int startBit = -1;
        for (int i = 0; i < 4; ++i) {
            if (lower <= tempBoundaries[i] && upper >= tempBoundaries[i + 1]) {
                if (startBit == -1) startBit = i;
                flags |= (1 << i);
            }
        }
    }

    // Обработка влажности (биты 4-7)
    auto humidIt = ranges.find(Sensors::HumidityIn);
    if (humidIt != ranges.end()) {
        int lower = humidIt->second.first;
        int upper = humidIt->second.second;

        for (int i = 0; i < 4; ++i) {
            if (lower <= humidBoundaries[i] && upper >= humidBoundaries[i + 1]) {
                flags |= (1 << (i + 4));
            }
        }
    }

    Logger::logInfo(QString("Protocol102: converted ranges to flags 0x%1").arg(flags, 2, 16, QChar('0')));

    return flags;
}


// ==================== ТИП ПОДДЕРЖКИ ====================
bool Protocol102::supportsControlFlags() const
{
    return true;
}

bool Protocol102::supportsControlRanges() const
{
    return false;
}


uint8_t Protocol102::bcdToByte(uint8_t value)
{
    uint8_t higher= (value >> 4) & 0x0F;
    uint8_t lower = value & 0x0F;
    return higher * 10 + lower;
}

//convert byte value to the bcd data format, 20(dec) = 0x20(hex)
uint8_t Protocol102::byteToBcd(uint8_t value)
{
    uint8_t bcdhigh = 0;

    while (value >= 10) {
        bcdhigh++;
        value -= 10;
    }
    return static_cast<uint8_t>(static_cast<uint8_t>(bcdhigh << 4) | value);
}


QByteArray Protocol102::buildReadStateCommand() const {
    return QByteArray();
}

QByteArray Protocol102::buildReadPreStateCommand() const {
    return QByteArray();
}

uint8_t Protocol102::parseDeviceState(const QByteArray& data) {
    return 10;
}