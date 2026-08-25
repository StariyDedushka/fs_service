// protocols/si3k/protocolsi3k.h
#ifndef PROTOCOLSI3K_H
#define PROTOCOLSI3K_H

#include "abstractserialprotocol.h"
#include "logging.h"

class ProtocolSi3k : public AbstractSerialProtocol
{
    Q_OBJECT

public:
    explicit ProtocolSi3k(QObject *parent = nullptr);
    ~ProtocolSi3k() override = default;

    // AbstractSerialProtocol interface
    QByteArray buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const override;
    bool parseForError(const QByteArray& data) const override;

    // Handshake
    uint8_t getHandshakeCommand() const override { return 57; }
    QByteArray buildHandshakeCommand() const override;
    bool isValidHandshakeResponse(const QByteArray &response) const override;
    QString parseDeviceType(const QByteArray &response) const override;

    // Дата/время
    QByteArray encodeDateTime(const QDateTime &dateTime) const override;
    QDateTime decodeDateTime(const QByteArray &data) const override;
    uint8_t getWriteDateTimeCommand() const override { return 50; }
    uint8_t getReadDateTimeCommand() const override { return 52; }
    uint8_t getApplyDateTimeCommand() const override { return 51; }
    QByteArray buildSetDateTimeCommands(const QDateTime &dt) const override;
    uint8_t getLogTimestampEepromStart() const override { return getSerialNumberEepromStart() + 4; }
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
    ProcessedLogBatch parseLogs(const QByteArray &data, int interval) override;
    uint32_t parseLogSize(const QByteArray &data) const override;
    std::pair<QDateTime, QDateTime> parseLogStartEndTime(const QByteArray& data) override;
    bool integratedControlRange() const override { return false; }

    // Состояние устройства
    uint8_t getStateCommand() const override { return 0xF0; }
    uint8_t getPreStateCommand() const override { return 0x00; }
    QByteArray buildReadStateCommand() const override;
    QByteArray buildReadPreStateCommand() const override;
    uint8_t parseDeviceState(const QByteArray& data) override;
    uint8_t parseDevicePrevState(const QByteArray& data) override;

    // Инспекции
    uint8_t getInspectionEepromStart() const override { return 0x00; }
    uint8_t getInspectionEepromLength() const override { return 1; }
    uint8_t getReadInspectionCommand() const override { return 59; }
    uint8_t getReadInspectionSizeCommand() const override { return 58; }
    QByteArray buildReadInspectionCommand() const override;
    QByteArray buildReadInspectionSizeCommand() const override;
    uint8_t getWriteInspectionCommand() const override { return 0x12; }
    QByteArray buildWriteInspectionCommand(uint8_t shift) const override;
    QVector<std::pair<qint64, qint64>> parseInspectionDateTime(const QByteArray& data, qint64 startTime) override;
    int parseInspectionSize(const QByteArray &data) const override;

    // Firmware
    uint8_t getReadFirmwareCommand() const override { return getReadEepromCommand(); }
    uint8_t getFirmwareEepromStart() const override { return 107; }
    uint8_t getFirmwareEepromLength() const override { return 3; }
    QString parseFirmwareVersion(const QByteArray &data) const override;
    QByteArray buildReadFirmwareCommand(uint8_t shift) override;

    // Serial Number
    uint8_t getReadSerialNumberCommand() const override { return getReadEepromCommand(); }
    uint8_t getSerialNumberEepromStart() const override { return 4; }
    uint8_t getSerialNumberEepromLength() const override { return 4; }
    QString parseSerialNumber(const QByteArray &data) const override;
    QByteArray buildReadSerialNumberCommand(uint8_t shift) override;

    // Timezone
    uint8_t getTimezoneEepromStart() const override { return 0x50; }
    uint8_t getTimezoneEepromLength() const override { return 6; }
    int parseTimezone(const QByteArray &data) const override;
    QByteArray encodeTimezone(int timezone) const override;

    // Control Range (контрольные интервалы для отслеживания нарушений)
    QByteArray buildControlRangeReadCommand() const override;
    uint8_t getReadControlRangeCommand() const override { return getReadEepromCommand(); }
    uint8_t getControlRangeEepromStart() const override { return 0x26; }
    uint8_t getControlRangeEepromLength() const override { return 4; }
    std::pair<int, int> parseControlRange(Sensors::ReadingType type, const QByteArray &data) const override;
    QByteArray buildControlRangeCommands(int lower, int upper, int shift) const override;
    QByteArray buildWriteControlSettingsCommand(const std::map<Sensors::ReadingType,
                                                               std::pair<int, int>> &ranges) const override;

    QByteArray buildSaveSettingsCommand() const override;
    uint8_t getSaveSettingsCommand() const override { return 0x40; }

    // Control Flags (заглушка)
    uint8_t getControlFlagsEeprom() const override;
    uint8_t getControlFlagsEepromLength() const override;
    uint8_t parseControlFlags(const QByteArray &data) const override;
    QByteArray buildSetControlFlagsCommand(uint8_t flags) const override;

    bool supportsControlFlags() const override;
    bool supportsControlRanges() const override;

    // Интервал и задержка
    uint8_t getMeasureIntervalEeprom() const override { return 0x3E; }
    uint8_t getStartDelayEeprom() const override { return 0x31; }
    QByteArray buildReadMeasureIntervalCommand() const override;
    QByteArray buildReadStartDelayCommand() const override;

    // Температура/Влажность
    uint8_t getReadTempHumidCommand() const override { return 0x00; }
    QByteArray buildGetTempHumidCommand() const override;
    float parseTemperatureHumidity(Sensors::ReadingType type, const QByteArray& data) const override;

    QString type() const override { return QStringLiteral("si3k"); }
    bool hasControlRange(Sensors::ReadingType range) override;

    QByteArray buildSetBaudRateCommand(uint32_t baud) override;
    bool parseBaudRateResponse(const QByteArray& data) override;
    QByteArray buildResetBaudRateCommand() override;
    bool parseResetBaudRateResponse(const QByteArray& data) override;

    // ==================== ТАБЛИЦА ДИАПАЗОНОВ ====================
    uint8_t getRangeTableTempStart() const override { return 0x24; }
    uint8_t getRangeTableTimeStart() const override { return 0x32; }
    uint8_t getRangeTableTypeAddr()  const override { return 0x3F; }
    uint8_t getRangeTableCount()     const override { return 15; }

    QByteArray buildReadRangeTableTempsCommand() const override;
    QByteArray buildReadRangeTableTimesCommand() const override;
    QByteArray buildReadRangeTableTypeCommand() const override;
    QVector<TableIntervals::RangeTableEntry> parseRangeTable(const QByteArray &tempData,
                                                             const QByteArray &timeData,
                                                             uint8_t typeByte) const override;
    QByteArray buildWriteRangeTableCommand(const QVector<TableIntervals::RangeTableEntry> &table) const override;

    // ==================== СЧЁТЧИКИ НАРУШЕНИЙ ====================
    uint8_t getViolationCountersEepromStart() const override { return 24; }
    uint8_t getTotalTimeReadCommand()       const override { return 54; }

    QByteArray buildReadViolationCountersCommand() const override;
    QByteArray buildReadTotalTimeCommand() const override;
    QVector<TableViolations::ViolationCounters> parseViolationCounters(const QByteArray &violationData,
                                                                      const QByteArray &totalTimeData) const override;

private:
    Data::LogPoint decodeRecord(quint8 b0, quint8 b1, int lower, int upper);
    QVector<Data::LogPoint> decodeLogOffset(const QByteArray& raw, int byteOffset,
                                            int measureInterval, int lower, int upper);
    int scoreRecords(const QVector<Data::LogPoint>& v);
    QVector<Data::LogPoint> decodeWithAutoAlign(const QByteArray& raw,
                                                int measureInterval, int lower, int upper);
};

#endif // PROTOCOLSI3K_H