#include "protocol1xx.h"
#include "serialmanager.h"

Protocol1xx::Protocol1xx(QObject *parent)
    : AbstractSerialProtocol(parent)
{
}

QByteArray Protocol1xx::buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const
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

bool Protocol1xx::isValidHandshakeResponse(const QByteArray &response) const
{
    if (response.size() < 2) return false;
    QString deviceName;
    for (char c : response) {
        deviceName += c;
    }
    return deviceName == "1xx" || deviceName == "2xx";
}

QString Protocol1xx::parseDeviceType(const QByteArray &response) const
{
    if (response.size() >= 1) {
        if (response[0] == '1') return "1xx";
        if (response[0] == '2') return "2xx";
    }
    return "1xx";
}

QByteArray Protocol1xx::encodeDateTime(const QDateTime &dateTime) const
{
    QByteArray result;
    result.append(static_cast<char>(dateTime.time().hour()));
    result.append(static_cast<char>(dateTime.time().minute()));
    result.append(static_cast<char>(dateTime.date().day()));
    result.append(static_cast<char>(dateTime.date().month()));
    result.append(static_cast<char>(dateTime.date().year() - 2000));
    return result;
}

QDateTime Protocol1xx::decodeDateTime(const QByteArray &data) const
{
    if (data.size() < 5) return QDateTime();
    QDateTime dt;
    dt.setTime(QTime(static_cast<uint8_t>(data[0]), static_cast<uint8_t>(data[1]), 0));
    dt.setDate(QDate(2000 + static_cast<uint8_t>(data[4]),
                     static_cast<uint8_t>(data[3]),
                     static_cast<uint8_t>(data[2])));
    return dt;
}

QByteArray Protocol1xx::buildSetDateTimeCommands(const QDateTime &dt) const
{
    QByteArray encoded = encodeDateTime(dt);
    QByteArray commands;

    if (encoded.size() >= 2) {
        commands.append(buildCommand(getWriteDateTimeCommand(),
                                     static_cast<uint8_t>(encoded[0]),
                                     static_cast<uint8_t>(encoded[1])));
    }
    if (encoded.size() >= 5) {
        commands.append(buildCommand(0x28, static_cast<uint8_t>(encoded[4]), 0));
        commands.append(buildCommand(0x29, static_cast<uint8_t>(encoded[3]),
                                     static_cast<uint8_t>(encoded[2])));
    }
    return commands;
}

QByteArray Protocol1xx::buildReadEepromCommand(uint8_t address) const
{
    return buildCommand(getReadEepromCommand(), 0, address);
}

QByteArray Protocol1xx::buildWriteEepromCommand(uint8_t address, uint8_t value) const
{
    return buildCommand(getWriteEepromCommand(), value, address);
}

QByteArray Protocol1xx::buildReadLogsCommand() const
{
    return buildCommand(getReadLogsCommand(), 0, 0);
}

QByteArray Protocol1xx::buildReadLogSizeCommand() const
{
    return buildCommand(getReadLogSizeCommand(), 0, 0);
}

QVector<Data::LogPoint> Protocol1xx::parseLogs(const QByteArray &data) const
{
    QVector<Data::LogPoint> logs;
    Q_UNUSED(data)
    return logs;
}

uint32_t Protocol1xx::parseLogSize(const QByteArray &data) const
{
    if (data.size() >= 4) {
        return static_cast<uint8_t>(data[0]) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[1])) << 8) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[2])) << 16) |
               (static_cast<uint32_t>(static_cast<uint8_t>(data[3])) << 24);
    }
    return 0;
}

// ==================== АСИНХРОННЫЕ МЕТОДЫ ДЛЯ 1XX ====================

void Protocol1xx::readLogsAsync(SerialManager* manager)
{
    // Для 1xx используем асинхронное чтение через readFlashAddr
    manager->readFlashAddr(getReadLogsCommand(), 0x00, 0x00,
                           manager->getStorage()->getBlockSizeValue());

    QByteArray response = manager->getReceivedData();
    QVector<Data::LogPoint> logs = parseLogsWithTimestamp(response, 0);
    manager->getStorage()->setLogData(logs);
    emit manager->logDataReady(logs);
}

void Protocol1xx::readInspectionsAsync(SerialManager* manager)
{
    manager->sendCommand(buildReadInspectionsSizeCommand());
    manager->waitForAnswer();

    QByteArray sizeResponse = manager->getReceivedData();
    int size = parseInspectionsSize(sizeResponse);

    if (size <= 0) {
        Logger::logInfo("No inspections data available");
        return;
    }

    manager->sendCommand(buildReadInspectionsCommand());
    manager->waitForAnswer();

    emit manager->inspectionsReadFinished();
}

void Protocol1xx::readControlRangeAsync(SerialManager* manager)
{
    manager->readFlashAddr(0x0A, 0x04, getControlRangeEepromStart(), 8);

    QByteArray data = manager->getReceivedData();
    if (data.size() >= 1) {
        int upper = static_cast<uint8_t>(data[1]);
        int lower = 0;
        manager->getStorage()->setControlRange("temperature", lower, upper);
        emit manager->controlRangeReadFinished("temperature", lower, upper);
    }
}

void Protocol1xx::readTimezoneAsync(SerialManager* manager)
{
    // 1xx не поддерживает timezone
    Q_UNUSED(manager)
    Logger::logInfo("1xx protocol doesn't support timezone");
}

QVector<Data::LogPoint> Protocol1xx::parseLogsWithTimestamp(const QByteArray& data, int measureInterval)
{
    Q_UNUSED(measureInterval)
    return parseLogs(data);
}

// ==================== ОСТАЛЬНЫЕ МЕТОДЫ 1XX ====================

QByteArray Protocol1xx::buildReadInspectionsCommand() const
{
    return buildCommand(getReadInspectionsCommand(), 0, 0);
}

QByteArray Protocol1xx::buildReadInspectionsSizeCommand() const
{
    return buildCommand(getReadInspectionsSizeCommand(), 0, 0);
}

int Protocol1xx::parseInspectionsSize(const QByteArray &data) const
{
    if (data.isEmpty()) return -1;
    return static_cast<uint8_t>(data[0]);
}

QString Protocol1xx::parseFirmwareVersion(const QByteArray &data) const
{
    QString version;
    for (char c : data) {
        version += QString::number(static_cast<uint8_t>(c));
    }
    return version;
}

QString Protocol1xx::parseSerialNumber(const QByteArray &data) const
{
    Q_UNUSED(data)
    return QString();
}

int Protocol1xx::parseTimezone(const QByteArray &data) const
{
    Q_UNUSED(data)
    return 0;
}

QByteArray Protocol1xx::encodeTimezone(int timezone) const
{
    Q_UNUSED(timezone)
    return QByteArray();
}

void Protocol1xx::parseControlRange(const QByteArray &data, int &lower, int &upper) const
{
    if (data.size() >= 1) {
        upper = static_cast<uint8_t>(data[0]);
        lower = 0;
    }
}

QByteArray Protocol1xx::buildControlRangeCommands(int lower, int upper) const
{
    Q_UNUSED(lower)
    return buildWriteEepromCommand(getControlRangeEepromStart(), static_cast<uint8_t>(upper));
}

void Protocol1xx::parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const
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