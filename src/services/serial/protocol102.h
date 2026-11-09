// protocols/102/protocol102.h
#ifndef PROTOCOL102_H
#define PROTOCOL102_H

#include "abstractserialprotocol.h"

class Protocol102 : public AbstractSerialProtocol
{
    Q_OBJECT

public:
    explicit Protocol102(QObject *parent = nullptr);
    ~Protocol102() override = default;

    // AbstractSerialProtocol interface
    QByteArray buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const override;
    bool parseForError(const QByteArray& data) const override;

    // Handshake
    uint8_t getHandshakeCommand() const override { return 0x15; }
    QByteArray buildHandshakeCommand() const override;
    bool isValidHandshakeResponse(const QByteArray &response) const override;
    QString parseDeviceType(const QByteArray &response) const override;

    // Дата/время
    QByteArray encodeDateTime(const QDateTime &dateTime) const override;
    QDateTime decodeDateTime(const QByteArray &data) const override;
    uint8_t getWriteDateTimeCommand() const override { return 0x27; }
    uint8_t getReadDateTimeCommand() const override { return 0x3E; }
    uint8_t getApplyDateTimeCommand() const override { return 0x00; }
    QByteArray buildSetDateTimeCommands(const QDateTime &dt) const override;
    uint8_t getLogTimestampEepromStart() const override { return 4; }
    uint8_t getLogTimestampEepromLength() const override { return 0; }
    QByteArray buildReadLogTimestampCommand(uint8_t shift) const override;

    // Состояние устройства
    uint8_t getStateCommand() const override { return 0x00; }
    uint8_t getPreStateCommand() const override { return 0x00; }
    QByteArray buildReadStateCommand() const override;
    QByteArray buildReadPreStateCommand() const override;
    uint8_t parseDeviceState(const QByteArray& data) override;
    uint8_t parseDevicePrevState(const QByteArray& data) override;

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
    ProcessedLogBatch parseLogs(const QByteArray &data, int interval) override;
    uint32_t parseLogSize(const QByteArray &data) const override;
    std::pair<QDateTime, QDateTime> parseLogStartEndTime(const QByteArray& data) override;
    bool integratedControlRange() const override { return true; }

    // Инспекции
    uint8_t getInspectionEepromStart() const override { return 0x12; }
    uint8_t getInspectionEepromLength() const override { return 4; }
    uint8_t getReadInspectionCommand() const override { return 0x15; }
    uint8_t getReadInspectionSizeCommand() const override { return 0x3A; }
    QByteArray buildReadInspectionCommand() const override;
    QByteArray buildReadInspectionSizeCommand() const override;
    uint8_t getWriteInspectionCommand() const override { return 0x12; }
    QByteArray buildWriteInspectionCommand(uint8_t shift) const override;
    QVector<std::pair<qint64, qint64>> parseInspectionDateTime(const QByteArray& data, qint64 startTime) override;
    int parseInspectionSize(const QByteArray &data) const override;

    // Firmware
    uint8_t getReadFirmwareCommand() const override { return 0x3D; }
    uint8_t getFirmwareEepromStart() const override { return 0x00; }
    uint8_t getFirmwareEepromLength() const override { return 1; }
    QString parseFirmwareVersion(const QByteArray &data) const override;

    // Serial Number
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

    // Control Range
    QByteArray buildControlRangeReadCommand() const override;
    uint8_t getReadControlRangeCommand() const override { return 0x0A; }
    uint8_t getControlRangeEepromStart() const override { return 0x18; }
    uint8_t getControlRangeEepromLength() const override { return 4; }
    std::pair<int, int> parseControlRange(Sensors::ReadingType type, const QByteArray &data) const override;
    QByteArray buildControlRangeCommands(int lower, int upper, int shift) const override;
    QByteArray buildWriteControlSettingsCommand(const std::map<Sensors::ReadingType,
                                                               std::pair<int, int>> &ranges) const override;

    // Control Flags
    uint8_t getControlFlagsEeprom() const override;
    uint8_t getControlFlagsEepromLength() const override;
    uint8_t parseControlFlags(const QByteArray &data) const override;
    QByteArray buildSetControlFlagsCommand(uint8_t flags) const override;
    std::map<Sensors::ReadingType, std::pair<int, int>> decodeControlFlags(uint8_t flags) const override;

    QByteArray buildSaveSettingsCommand() const override;
    uint8_t getSaveSettingsCommand() const override { return 0x40; }

    bool supportsControlFlags() const override;
    bool supportsControlRanges() const override;

    // Интервал и задержка
    // getMeasureIntervalEeprom()/getStartDelayEeprom() below are unresearched
    // placeholders (both 0x00, same as this protocol's other never-implemented
    // fields) -- NOT real EEPROM addresses. supportsMeasureInterval()/
    // supportsStartDelay() == false is what actually matters: it stops
    // SerialManager from ever building/sending a write using these placeholder
    // values. Confirmed via cross-reference against FSTool (the reference
    // implementation): FSTool never writes a measure-interval or start-delay value
    // for a 102 device anywhere in its source. See docs/claude/eeprom-102-forensics.md.
    bool supportsMeasureInterval() const override { return false; }
    bool supportsStartDelay() const override { return false; }
    uint8_t getMeasureIntervalEeprom() const override { return 0x00; }
    uint8_t getStartDelayEeprom() const override { return 0x00; }
    QByteArray buildReadMeasureIntervalCommand() const override;
    QByteArray buildReadStartDelayCommand() const override;

    // Температура/Влажность
    uint8_t getReadTempHumidCommand() const override { return 0x14; }
    QByteArray buildGetTempHumidCommand() const override;
    float parseTemperatureHumidity(Sensors::ReadingType type, const QByteArray& data) const override;

    QString type() const override { return QStringLiteral("102"); }
    bool hasControlRange(Sensors::ReadingType range) override;
    bool supportsSdCard() const override { return true; }
    // Read-only factory verification (поверка) date -- see the base-class comment.
    bool supportsVerificationDate() const override { return true; }
    uint8_t getVerificationDateFlagEeprom() const override { return 0x4D; }
    uint8_t getVerificationDateEepromStart() const override { return 0x12; }

    QByteArray buildSetBaudRateCommand(uint32_t baud) override;
    QByteArray buildResetBaudRateCommand() override;
    bool parseBaudRateResponse(const QByteArray& data) override;
    bool parseResetBaudRateResponse(const QByteArray& data) override;

private:
    uint8_t rangesToFlags(const std::map<Sensors::ReadingType, std::pair<int, int>> &ranges) const;
    uint8_t bcdToByte(uint8_t value);
    uint8_t byteToBcd(uint8_t value);
};

#endif // PROTOCOL102_H