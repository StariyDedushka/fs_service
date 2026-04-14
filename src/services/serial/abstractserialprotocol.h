#ifndef ABSTRACTSERIALPROTOCOL_H
#define ABSTRACTSERIALPROTOCOL_H

#include <QObject>
#include <QByteArray>
#include <QDateTime>
#include <QVector>
#include "data_structures.h"

class SerialManager;

class AbstractSerialProtocol : public QObject
{
    Q_OBJECT

public:
    explicit AbstractSerialProtocol(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AbstractSerialProtocol() = default;

    // Базовые команды
    virtual QByteArray buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const = 0;

    // Handshake
    virtual uint8_t getHandshakeCommand() const = 0;
    virtual bool isValidHandshakeResponse(const QByteArray &response) const = 0;
    virtual QString parseDeviceType(const QByteArray &response) const = 0;

    // Дата/время
    virtual QByteArray encodeDateTime(const QDateTime &dateTime) const = 0;
    virtual QDateTime decodeDateTime(const QByteArray &data) const = 0;
    virtual uint8_t getWriteDateTimeCommand() const = 0;
    virtual uint8_t getReadDateTimeCommand() const = 0;
    virtual uint8_t getApplyDateTimeCommand() const = 0;
    virtual QByteArray buildSetDateTimeCommands(const QDateTime &dt) const = 0;

    // EEPROM
    virtual uint8_t getReadEepromCommand() const = 0;
    virtual uint8_t getWriteEepromCommand() const = 0;
    virtual QByteArray buildReadEepromCommand(uint8_t address) const = 0;
    virtual QByteArray buildWriteEepromCommand(uint8_t address, uint8_t value) const = 0;

    // Логи
    virtual uint8_t getReadLogsCommand() const = 0;
    virtual uint8_t getReadLogSizeCommand() const = 0;
    virtual QByteArray buildReadLogsCommand() const = 0;
    virtual QByteArray buildReadLogSizeCommand() const = 0;
    virtual QVector<Data::LogPoint> parseLogs(const QByteArray &data) const = 0;
    virtual uint32_t parseLogSize(const QByteArray &data) const = 0;

    // Асинхронное чтение логов (для 1xx)
    virtual void readLogsAsync(SerialManager* manager) = 0;
    virtual void readInspectionsAsync(SerialManager* manager) = 0;
    virtual void readControlRangeAsync(SerialManager* manager) = 0;
    virtual void readTimezoneAsync(SerialManager* manager) = 0;

    // Парсинг логов с timestamp
    virtual QVector<Data::LogPoint> parseLogsWithTimestamp(const QByteArray& data, int measureInterval) = 0;

    // Инспекции
    virtual uint8_t getReadInspectionsCommand() const = 0;
    virtual uint8_t getReadInspectionsSizeCommand() const = 0;
    virtual QByteArray buildReadInspectionsCommand() const = 0;
    virtual QByteArray buildReadInspectionsSizeCommand() const = 0;
    virtual int parseInspectionsSize(const QByteArray &data) const = 0;

    // Firmware
    virtual uint8_t getReadFirmwareCommand() const = 0;
    virtual uint8_t getFirmwareEepromStart() const = 0;
    virtual uint8_t getFirmwareEepromLength() const = 0;
    virtual QString parseFirmwareVersion(const QByteArray &data) const = 0;

    // Serial Number
    virtual uint8_t getSerialNumberEepromStart() const = 0;
    virtual uint8_t getSerialNumberEepromLength() const = 0;
    virtual QString parseSerialNumber(const QByteArray &data) const = 0;

    // Timezone
    virtual uint8_t getTimezoneEepromStart() const = 0;
    virtual uint8_t getTimezoneEepromLength() const = 0;
    virtual int parseTimezone(const QByteArray &data) const = 0;
    virtual QByteArray encodeTimezone(int timezone) const = 0;

    // Control Range
    virtual uint8_t getControlRangeEepromStart() const = 0;
    virtual uint8_t getControlRangeEepromLength() const = 0;
    virtual void parseControlRange(const QByteArray &data, int &lower, int &upper) const = 0;
    virtual QByteArray buildControlRangeCommands(int lower, int upper) const = 0;

    // Интервал и задержка
    virtual uint8_t getMeasureIntervalEeprom() const = 0;
    virtual uint8_t getStartDelayEeprom() const = 0;

    // Температура/Влажность
    virtual uint8_t getReadTempHumidCommand() const = 0;
    virtual void parseTemperatureHumidity(const QByteArray &data, float &temp, float &humid) const = 0;

    virtual QString protocolType() const = 0;

protected:
    uint8_t calculateChecksum(uint8_t command, uint8_t data1, uint8_t data2) const {
        return command + data1 + data2;
    }
};

#endif // ABSTRACTSERIALPROTOCOL_H