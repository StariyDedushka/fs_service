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
    return buildCommand(getLogTimestampEepromStart(), 0, getReadLogTi);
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

QByteArray Protocol102::buildReadInspectionsCommand() const
{
    return buildCommand(getReadInspectionsCommand(), 0, 0);
}

QByteArray Protocol102::buildReadInspectionsSizeCommand() const
{
    return buildCommand(getReadInspectionsSizeCommand(), 0, 0);
}

int Protocol102::parseInspectionsSize(const QByteArray &data) const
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

    // Байт 1 содержит флаги контрольных диапазонов (8 флагов = 8 диапазонов)
    uint8_t flags = static_cast<uint8_t>(data[1]);

    // Предопределённые границы
    const uint8_t tempArray[]{0, 2, 8, 15, 25, 30};
    const uint8_t humidArray[]{0, 20, 30, 50, 65, 80};

    // Парсим флаги в массив bool (индексы 1..8)
    bool settings[9] = {false};
    int count = 0;
    for (int it = 1; it <= 128; it <<= 1) {
        ++count;
        settings[count] = (flags & it) != 0;
    }

    if (type == Sensors::TemperatureIn || type == Sensors::TemperatureIn) {
        // Индексы 1-4: диапазоны температуры
        int startTemp = 0;
        int endTemp = 0;
        for (int it = 1; it <= 4; ++it) {
            if (settings[it] && !startTemp) {
                startTemp = it;
            }
            if (settings[it]) {
                endTemp = it + 1;
            }
        }

        int lower = (startTemp > 0) ? tempArray[startTemp] : 0;
        int upper = (endTemp > 0) ? tempArray[endTemp] : 0;

        qDebug() << "Protocol102::parseControlRange temperature:" << lower << ".." << upper;
        return {lower, upper};
    }
    else if (type == Sensors::HumidityOut || type == Sensors::HumidityIn) {
        // Индексы 5-8: диапазоны влажности
        int startHumid = 0;
        int endHumid = 0;
        for (int it = 5; it <= 8; ++it) {
            if (settings[it] && !startHumid) {
                startHumid = it - 4;
            }
            if (settings[it]) {
                endHumid = it - 3;
            }
        }

        int lower = (startHumid > 0) ? humidArray[startHumid] : 0;
        int upper = (endHumid > 0) ? humidArray[endHumid] : 0;

        qDebug() << "Protocol102::parseControlRange humidityIn:" << lower << ".." << upper;
        return {lower, upper};
    }

    qWarning() << "Protocol102::parseControlRange: unknown sensor type" << static_cast<int>(type);
    return {0, 0};
}

QByteArray Protocol102::buildControlRangeCommands(int lower, int upper) const
{
    Q_UNUSED(lower)
    return buildWriteEepromCommand(static_cast<uint8_t>(upper), getControlRangeEepromStart());
}

void Protocol102::parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const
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

void Protocol102::parseControlRanges8(const QByteArray &data,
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
    qWarning() << "Protocol102::parseControlRanges8: not supported";
}

std::array<bool, 9> Protocol102::createButtonsMaskByte() {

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


// ==================== CONTROL RANGES 8 (заглушка) ====================
QByteArray Protocol102::buildControlRanges8Commands(int inTempLower, int inTempUpper,
                                                    int outTempLower, int outTempUpper,
                                                    int inHumidLower, int inHumidUpper,
                                                    int outHumidLower, int outHumidUpper) const
{
    Q_UNUSED(inTempLower); Q_UNUSED(inTempUpper);
    Q_UNUSED(outTempLower); Q_UNUSED(outTempUpper);
    Q_UNUSED(inHumidLower); Q_UNUSED(inHumidUpper);
    Q_UNUSED(outHumidLower); Q_UNUSED(outHumidUpper);
    qWarning() << "Protocol102::buildControlRanges8Commands: not supported";
    return QByteArray();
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
