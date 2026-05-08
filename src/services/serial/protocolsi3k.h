#ifndef PROTOCOLSI3K_H
#define PROTOCOLSI3K_H

#include "abstractserialprotocol.h"

class ProtocolSi3k : public AbstractSerialProtocol
{
    Q_OBJECT

public:
    explicit ProtocolSi3k(QObject *parent = nullptr);
    ~ProtocolSi3k() override = default;

    // AbstractSerialProtocol interface
    QByteArray buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const override;

    // Handshake
    uint8_t getHandshakeCommand() const override { return 57; }
    bool isValidHandshakeResponse(const QByteArray &response) const override;
    QString parseDeviceType(const QByteArray &response) const override;

    // Дата/время
    QByteArray encodeDateTime(const QDateTime &dateTime) const override;
    QDateTime decodeDateTime(const QByteArray &data) const override;
    uint8_t getWriteDateTimeCommand() const override { return 50; }
    uint8_t getReadDateTimeCommand() const override { return 0x3E; }
    uint8_t getApplyDateTimeCommand() const override { return 51; }
    QByteArray buildSetDateTimeCommands(const QDateTime &dt) const override;
    uint8_t getLogTimestampEepromStart() const override { return EEPROM_SN_SHIFT + 4; }
    uint8_t getLogTimestampEepromLength() const override { return 8; }
    QByteArray buildReadLogTimestampCommand(uint8_t shift) const override;

    // EEPROM
    uint8_t getReadEepromCommand() const override { return 7; }
    uint8_t getWriteEepromCommand() const override { return 8; }
    QByteArray buildReadEepromCommand(uint8_t shift) const override;
    QByteArray buildWriteEepromCommand(uint8_t value, uint8_t shift) const override;

    // Логи
    uint8_t getReadLogsCommand() const override { return 56; }
    uint8_t getReadLogSizeCommand() const override { return 55; }
    QByteArray buildReadLogsCommand() const override;
    QByteArray buildReadLogSizeCommand() const override;
    QVector<Data::LogPoint> parseLogs(const QByteArray &data, int interval) override;
    uint32_t parseLogSize(const QByteArray &data) const override;
    std::pair<QDateTime, QDateTime> parseLogStartEndTime(const QByteArray& data) override;

    // QVector<Data::LogPoint> parseLogsWithTimestamp(const QByteArray& data, int measureInterval) override;

    // Инспекции
    uint8_t getReadInspectionsCommand() const override { return 59; }
    uint8_t getReadInspectionsSizeCommand() const override { return 58; }
    QByteArray buildReadInspectionsCommand() const override;
    QByteArray buildReadInspectionsSizeCommand() const override;
    int parseInspectionsSize(const QByteArray &data) const override;

    // Firmware
    uint8_t getReadFirmwareCommand() const override { return 7; }
    uint8_t getFirmwareEepromStart() const override { return 107; }
    uint8_t getFirmwareEepromLength() const override { return 3; }
    QString parseFirmwareVersion(const QByteArray &data) const override;
    QByteArray buildReadFirmwareCommand(uint8_t shift) override;

    // Serial Number
    uint8_t getReadSerialNumberCommand() const override { return 0x15; }
    uint8_t getSerialNumberEepromStart() const override { return 4; }
    uint8_t getSerialNumberEepromLength() const override { return 4; }
    QString parseSerialNumber(const QByteArray &data) const override;
    QByteArray buildReadSerialNumberCommand(uint8_t shift) override;

    // Timezone
    uint8_t getTimezoneEepromStart() const override { return 0x50; }
    uint8_t getTimezoneEepromLength() const override { return 6; }
    int parseTimezone(const QByteArray &data) const override;
    QByteArray encodeTimezone(int timezone) const override;

    // Control Range
    QByteArray buildControlRangeReadCommand(uint8_t shift) const override;
    uint8_t getReadControlRangeCommand() const override { return 7; }
    uint8_t getControlRangeEepromStart() const override { return 0x24; }
    uint8_t getControlRangeEepromLength() const override { return 4; }
    std::pair<int, int> parseControlRange(Sensors::ReadingType type, const QByteArray &data) const override;
    QByteArray buildControlRangeCommands(int lower, int upper) const override;

    // ==================== CONTROL FLAGS (заглушка) ====================
    uint8_t getControlFlagsEeprom() const override;
    uint8_t getControlFlagsEepromLength() const override;
    uint8_t parseControlFlags(const QByteArray &data) const override;
    QByteArray buildSetControlFlagsCommand(uint8_t flags) const override;

    // ==================== CONTROL RANGES 8 (заглушка) ====================
    QByteArray buildControlRanges8Commands(int inTempLower, int inTempUpper,
                                           int outTempLower, int outTempUpper,
                                           int inHumidLower, int inHumidUpper,
                                           int outHumidLower, int outHumidUpper) const override;
    void parseControlRanges8(const QByteArray &data,
                             int &inTempLower, int &inTempUpper,
                             int &outTempLower, int &outTempUpper,
                             int &inHumidLower, int &inHumidUpper,
                             int &outHumidLower, int &outHumidUpper) const override;

    // ==================== ТИП ПОДДЕРЖКИ ====================
    bool supportsControlFlags() const override;
    bool supportsControlRanges() const override;

    // Интервал и задержка
    uint8_t getMeasureIntervalEeprom() const override { return 0x3E; }
    uint8_t getStartDelayEeprom() const override { return 0x31; }

    // Температура/Влажность
    uint8_t getReadTempHumidCommand() const override { return 0x14; }
    void parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const override;

    QString type() const override { return QStringLiteral("si3k"); }

private:
    // std::pair<QDateTime, QDateTime> parseLogStartEndTime(const QByteArray& data);
    Data::LogPoint decodeRecord(quint8 b0, quint8 b1, int lower, int upper);
    QVector<Data::LogPoint> decodeLogOffset(const QByteArray& raw, int byteOffset, int measureInterval, int lower, int upper);
    int scoreRecords(const QVector<Data::LogPoint>& v);
    QVector<Data::LogPoint> decodeWithAutoAlign(const QByteArray& raw, int measureInterval, int lower, int upper);
};

#endif // PROTOCOLSI3K_H