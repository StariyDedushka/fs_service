// abstractserialprotocol.h
#ifndef ABSTRACTSERIALPROTOCOL_H
#define ABSTRACTSERIALPROTOCOL_H

#include <QObject>
#include <QByteArray>
#include <QDateTime>
#include <QVector>
#include <map>
#include "data_structures.h"

class AbstractSerialProtocol : public QObject
{
    Q_OBJECT

public:
    explicit AbstractSerialProtocol(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AbstractSerialProtocol() = default;

    // Базовые команды
    virtual QByteArray buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const = 0;
    virtual bool parseForError(const QByteArray& data) const = 0;

    // Handshake
    virtual uint8_t getHandshakeCommand() const = 0;
    virtual QByteArray buildHandshakeCommand() const = 0;
    virtual bool isValidHandshakeResponse(const QByteArray &response) const = 0;
    virtual QString parseDeviceType(const QByteArray &response) const = 0;

    // Дата/время
    virtual QByteArray encodeDateTime(const QDateTime &dateTime) const = 0;
    virtual QDateTime decodeDateTime(const QByteArray &data) const = 0;
    virtual uint8_t getWriteDateTimeCommand() const = 0;
    virtual uint8_t getReadDateTimeCommand() const = 0;
    virtual uint8_t getApplyDateTimeCommand() const = 0;
    virtual QByteArray buildSetDateTimeCommands(const QDateTime &dt) const = 0;
    virtual uint8_t getLogTimestampEepromStart() const = 0;
    virtual uint8_t getLogTimestampEepromLength() const = 0;
    virtual QByteArray buildReadLogTimestampCommand(uint8_t address) const = 0;

    // Состояние устройства
    virtual uint8_t getStateCommand() const = 0;
    virtual uint8_t getPreStateCommand() const = 0;
    virtual QByteArray buildReadStateCommand() const = 0;
    virtual QByteArray buildReadPreStateCommand() const = 0;
    virtual uint8_t parseDeviceState(const QByteArray& data) = 0;
    virtual uint8_t parseDevicePrevState(const QByteArray& data) = 0;

    // EEPROM
    virtual uint8_t getReadEepromCommand() const = 0;
    virtual uint8_t getWriteEepromCommand() const = 0;
    virtual QByteArray buildReadEepromCommand(uint8_t address) const = 0;
    virtual QByteArray buildWriteEepromCommand(uint8_t value, uint8_t address) const = 0;

    // Логи
    virtual uint8_t getReadLogsCommand() const = 0;
    virtual uint8_t getReadLogSizeCommand() const = 0;
    virtual QByteArray buildReadLogsCommand() const = 0;
    virtual QByteArray buildReadLogSizeCommand() const = 0;
    virtual ProcessedLogBatch parseLogs(const QByteArray& raw, int interval) = 0;
    virtual uint32_t parseLogSize(const QByteArray &data) const = 0;
    virtual std::pair<QDateTime, QDateTime> parseLogStartEndTime(const QByteArray& data) = 0;
    virtual bool integratedControlRange() const = 0;


    // Настройки
    virtual QByteArray buildSaveSettingsCommand() const = 0;
    virtual uint8_t getSaveSettingsCommand() const = 0;

    // Инспекции
    virtual uint8_t getInspectionEepromStart() const = 0;
    virtual uint8_t getInspectionEepromLength() const = 0;
    virtual uint8_t getReadInspectionCommand() const = 0;
    virtual uint8_t getReadInspectionSizeCommand() const = 0;
    virtual QByteArray buildReadInspectionCommand() const = 0;
    virtual QByteArray buildReadInspectionSizeCommand() const = 0;
    virtual uint8_t getWriteInspectionCommand() const = 0;
    virtual QByteArray buildWriteInspectionCommand(uint8_t shift) const = 0;
    virtual int parseInspectionSize(const QByteArray &data) const = 0;
    // qint64, not long -- these are Unix epoch-seconds values; long is 32-bit on
    // Windows (LLP64) but 64-bit on Linux (LP64). See
    // docs/claude/windows-epoch-forensics.md.
    virtual QVector<std::pair<qint64, qint64>> parseInspectionDateTime(const QByteArray& data, qint64 startTime) = 0;

    // Verification date (поверка) -- read-only factory calibration date, 102/212
    // only, matching the reference tool (FSTool): a "date is set" flag byte at 0x4D,
    // then four BCD bytes at 0x12..0x15 (year/100, year%100, month, day). The app
    // never writes it; it is displayed and printed in reports as "Следующая поверка"
    // = date + 2 years, exactly like the reference tool. Default: unsupported.
    virtual bool supportsVerificationDate() const { return false; }
    virtual uint8_t getVerificationDateFlagEeprom() const { return 0; }
    virtual uint8_t getVerificationDateEepromStart() const { return 0; }

    // Firmware
    virtual uint8_t getReadFirmwareCommand() const = 0;
    virtual QByteArray buildReadFirmwareCommand(uint8_t address) = 0;
    virtual uint8_t getFirmwareEepromStart() const = 0;
    virtual uint8_t getFirmwareEepromLength() const = 0;
    virtual QString parseFirmwareVersion(const QByteArray &data) const = 0;

    // Serial Number
    virtual uint8_t getReadSerialNumberCommand() const = 0;
    virtual uint8_t getSerialNumberEepromStart() const = 0;
    virtual uint8_t getSerialNumberEepromLength() const = 0;
    virtual QString parseSerialNumber(const QByteArray &data) const = 0;
    virtual QByteArray buildReadSerialNumberCommand(uint8_t address) = 0;

    // Timezone
    virtual uint8_t getTimezoneEepromStart() const = 0;
    virtual uint8_t getTimezoneEepromLength() const = 0;
    virtual int parseTimezone(const QByteArray &data) const = 0;
    virtual QByteArray encodeTimezone(int timezone) const = 0;

    // Control Range
    virtual uint8_t getReadControlRangeCommand() const = 0;
    virtual uint8_t getControlRangeEepromStart() const = 0;
    virtual uint8_t getControlRangeEepromLength() const = 0;
    virtual std::pair<int, int> parseControlRange(Sensors::ReadingType type, const QByteArray &data) const = 0;
    virtual QByteArray buildControlRangeReadCommand() const = 0;
    virtual QByteArray buildControlRangeCommands(int lower, int upper, int shift) const = 0;

    // Control Flags
    virtual uint8_t getControlFlagsEeprom() const = 0;
    virtual uint8_t getControlFlagsEepromLength() const = 0;
    virtual uint8_t parseControlFlags(const QByteArray &data) const = 0;
    virtual QByteArray buildSetControlFlagsCommand(uint8_t flags) const = 0;
    // Decodes a raw control-flags byte (as returned by parseControlFlags()) back
    // into per-sensor ranges -- the inverse of whatever a protocol using the raw
    // flags-byte scheme encodes ranges into that byte with. Defaulted empty since
    // only protocols where supportsControlFlags() is true (currently just 102) need
    // it; protocols using supportsControlRanges() instead already get per-sensor
    // ranges directly via parseControlRange().
    virtual std::map<Sensors::ReadingType, std::pair<int, int>> decodeControlFlags(uint8_t flags) const { Q_UNUSED(flags); return {}; }

    virtual bool supportsControlFlags() const = 0;
    virtual bool supportsControlRanges() const = 0;

    // Интервал и задержка
    virtual QByteArray buildReadMeasureIntervalCommand() const = 0;
    virtual QByteArray buildReadStartDelayCommand() const = 0;
    virtual uint8_t getMeasureIntervalEeprom() const = 0;
    virtual uint8_t getStartDelayEeprom() const = 0;
    // False only for a protocol where this specific EEPROM address was never
    // actually researched (getMeasureIntervalEeprom()/getStartDelayEeprom() is an
    // unimplemented placeholder, not a real address) -- SerialManager::
    // writeMeasureInterval()/writeStartDelay() must not attempt an EEPROM write at
    // all when the corresponding flag is false, matching the existing
    // hasControlRange() guard pattern writeControlRange() already uses for the same
    // kind of per-field capability check. Kept as two independent flags rather than
    // one combined one -- a protocol could plausibly support only one of the two
    // fields, and conflating them would silently misrepresent that case. Default
    // true matches every protocol that actually implements the field (has a real
    // address and a working read). See docs/claude/eeprom-102-forensics.md.
    virtual bool supportsMeasureInterval() const { return true; }
    virtual bool supportsStartDelay() const { return true; }

    // Температура/Влажность
    virtual uint8_t getReadTempHumidCommand() const = 0;
    virtual QByteArray buildGetTempHumidCommand() const = 0;
    virtual float parseTemperatureHumidity(Sensors::ReadingType type, const QByteArray& data) const = 0;

    virtual QString type() const = 0;

    virtual bool hasControlRange(Sensors::ReadingType range) = 0;
    virtual QByteArray buildWriteControlSettingsCommand(const std::map<Sensors::ReadingType,
                                                                       std::pair<int, int>> &ranges) const = 0;

    // Baud rate
    virtual QByteArray buildSetBaudRateCommand(uint32_t baud) = 0;
    virtual QByteArray buildResetBaudRateCommand() = 0;
    virtual bool parseBaudRateResponse(const QByteArray& data) = 0;
    // Ack for buildResetBaudRateCommand() — a distinct command byte from
    // buildSetBaudRateCommand(), so it needs its own response check.
    virtual bool parseResetBaudRateResponse(const QByteArray& data) = 0;

    // ==================== ТАБЛИЦА ДИАПАЗОНОВ ====================
    virtual uint8_t getRangeTableTempStart() const { return 0; }
    virtual uint8_t getRangeTableTimeStart() const { return 0; }
    virtual uint8_t getRangeTableTypeAddr()  const { return 0; }
    virtual uint8_t getRangeTableCount()     const { return 0; }

    virtual QByteArray buildReadRangeTableTempsCommand() const { return QByteArray(); }
    virtual QByteArray buildReadRangeTableTimesCommand() const { return QByteArray(); }
    virtual QByteArray buildReadRangeTableTypeCommand() const { return QByteArray(); }
    virtual QVector<TableIntervals::RangeTableEntry> parseRangeTable(const QByteArray &, const QByteArray &, uint8_t) const { return {}; }
    virtual QByteArray buildWriteRangeTableCommand(const QVector<TableIntervals::RangeTableEntry> &) const { return QByteArray(); }

    // ==================== СЧЁТЧИКИ НАРУШЕНИЙ ====================
    virtual uint8_t getViolationCountersEepromStart() const { return 0; }
    virtual uint8_t getTotalTimeReadCommand()       const { return 0; }

    virtual QByteArray buildReadViolationCountersCommand() const { return QByteArray(); }
    virtual QByteArray buildReadTotalTimeCommand() const { return QByteArray(); }
    virtual QVector<TableViolations::ViolationCounters> parseViolationCounters(const QByteArray &, const QByteArray &) const { return {}; }

    // ==================== SD-КАРТА ====================
    // Only 102/212 write logs to an SD card; default false so ProtocolSi3k (and any
    // future protocol) doesn't need to override this to stay instantiable.
    virtual bool supportsSdCard() const { return false; }

protected:
    uint8_t calculateChecksum(uint8_t command, uint8_t data1, uint8_t data2) const {
        return command + data1 + data2;
    }

    uint16_t selectBits(const QByteArray& data, uint8_t& startBit, uint8_t length, uint32_t iter) const {
        uint16_t value = 0;
        for(int i = 0; i < length; ++i){
            uint32_t byteIndex = (startBit + i) / 8 + iter;
            uint8_t bitIndex = 7 - ((startBit + i) % 8);
            value <<= 1;
            value |= data[byteIndex] >> bitIndex & 0x01;
        }
        startBit += length;
        return value;
    }
};

#endif // ABSTRACTSERIALPROTOCOL_H