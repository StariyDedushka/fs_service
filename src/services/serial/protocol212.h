#ifndef PROTOCOL212_H
#define PROTOCOL212_H

#include "abstractserialprotocol.h"

class Protocol212 : public AbstractSerialProtocol
{
    Q_OBJECT

public:
    explicit Protocol212(QObject *parent = nullptr);
    ~Protocol212() override = default;

    // Базовые команды
    QByteArray buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const override;

    // Handshake
    uint8_t getHandshakeCommand() const override { return 0x15; }
    bool isValidHandshakeResponse(const QByteArray &response) const override;
    QString parseDeviceType(const QByteArray &response) const override;

    // Дата/время
    QByteArray encodeDateTime(const QDateTime &dateTime) const override;
    QDateTime decodeDateTime(const QByteArray &data) const override;
    uint8_t getWriteDateTimeCommand() const override { return 0x27; }
    uint8_t getReadDateTimeCommand() const override { return 0x3E; }
    uint8_t getApplyDateTimeCommand() const override { return 0x00; }
    QByteArray buildSetDateTimeCommands(const QDateTime &dt) const override;
    uint8_t getLogTimestampEepromStart() const override { return 0x00; }
    uint8_t getLogTimestampEepromLength() const override { return 8; }
    QByteArray buildReadLogTimestampCommand(uint8_t shift) const override;

    // EEPROM
    uint8_t getReadEepromCommand() const override { return 0x07; }
    uint8_t getWriteEepromCommand() const override { return 0x08; }
    QByteArray buildReadEepromCommand(uint8_t shift) const override;
    QByteArray buildWriteEepromCommand(uint8_t value, uint8_t shift) const override;
    QByteArray buildReadFirmwareCommand(uint8_t shift) override;

    // Логи
    uint8_t getReadLogsCommand() const override { return 0x38; }
    uint8_t getReadLogSizeCommand() const override { return 0x37; }
    QByteArray buildReadLogsCommand() const override;
    QByteArray buildReadLogSizeCommand() const override;
    QVector<Data::LogPoint> parseLogs(const QByteArray &data, int interval) override;
    uint32_t parseLogSize(const QByteArray &data) const override;
    std::pair<QDateTime, QDateTime> parseLogStartEndTime(const QByteArray& data) override;

    // Инспекции
    uint8_t getReadInspectionsCommand() const override { return 0x3B; }
    uint8_t getReadInspectionsSizeCommand() const override { return 0x3A; }
    QByteArray buildReadInspectionsCommand() const override;
    QByteArray buildReadInspectionsSizeCommand() const override;
    int parseInspectionsSize(const QByteArray &data) const override;

    // Прошивка
    uint8_t getReadFirmwareCommand() const override { return 0x3D; }
    uint8_t getFirmwareEepromStart() const override { return 0x00; }
    uint8_t getFirmwareEepromLength() const override { return 1; }
    QString parseFirmwareVersion(const QByteArray &data) const override;

    // Серийный номер
    uint8_t getReadSerialNumberCommand() const override { return 0x15; }
    uint8_t getSerialNumberEepromStart() const override { return 0x00; }
    uint8_t getSerialNumberEepromLength() const override { return 1; }
    QString parseSerialNumber(const QByteArray &data) const override;
    QByteArray buildReadSerialNumberCommand(uint8_t shift) override;

    // Timezone
    uint8_t getTimezoneEepromStart() const override { return 0x00; }
    uint8_t getTimezoneEepromLength() const override { return 0; }
    int parseTimezone(const QByteArray &data) const override;
    QByteArray encodeTimezone(int timezone) const override;

    // Control Range (для 212 - 8 байт)
    QByteArray buildControlRangeReadCommand(uint8_t shift) const override;
    uint8_t getReadControlRangeCommand() const override { return 0x0A; }
    uint8_t getControlRangeEepromStart() const override { return 0x44; }
    uint8_t getControlRangeEepromLength() const override { return 8; }
    std::pair<int, int> parseControlRange(Sensors::ReadingType type, const QByteArray &data) const override;

    // CONTROL FLAGS (заглушка)
    uint8_t getControlFlagsEeprom() const override;
    uint8_t getControlFlagsEepromLength() const override;
    uint8_t parseControlFlags(const QByteArray &data) const override;
    QByteArray buildSetControlFlagsCommand(uint8_t flags) const override;

    // CONTROL RANGE (для si3k - заглушка)
    QByteArray buildControlRangeCommands(int lower, int upper) const override;

    // CONTROL RANGES 8 (для 212)
    QByteArray buildControlRanges8Commands(int inTempLower, int inTempUpper,
                                           int outTempLower, int outTempUpper,
                                           int inHumidLower, int inHumidUpper,
                                           int outHumidLower, int outHumidUpper) const override;

    void parseControlRanges8(const QByteArray &data,
                             int &inTempLower, int &inTempUpper,
                             int &outTempLower, int &outTempUpper,
                             int &inHumidLower, int &inHumidUpper,
                             int &outHumidLower, int &outHumidUpper) const override;

    // SENSOR SELECT (заглушка)
    // uint8_t getSensorSelectEeprom() const override;
    // bool parseSensorSelect(const QByteArray &data) const override;
    // QByteArray buildSetSensorSelectCommand(bool useInner) const override;

    // Интервал и задержка
    uint8_t getMeasureIntervalEeprom() const override { return 0x20; }
    uint8_t getStartDelayEeprom() const override { return 0x21; }

    // Температура/Влажность
    uint8_t getReadTempHumidCommand() const override { return 0x14; }
    void parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const override;

    // Тип протокола
    QString type() const override { return QStringLiteral("212"); }

    // Тип поддержки
    bool supportsControlFlags() const override;
    bool supportsControlRanges() const override;

private:
    uint8_t calculateChecksum(uint8_t cmd, uint8_t data1, uint8_t data2) const;
};

#endif // PROTOCOL212_H
