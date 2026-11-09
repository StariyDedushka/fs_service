// abstractserialprotocol.h
#ifndef ABSTRACTSERIALPROTOCOL_H
#define ABSTRACTSERIALPROTOCOL_H

#include <QObject>
#include <QByteArray>
#include <QVector>
#include <QtDebug>

class AbstractSerialProtocol : public QObject
{
    Q_OBJECT

public:
    explicit AbstractSerialProtocol(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AbstractSerialProtocol() = default;

    // Базовые команды
    virtual QByteArray buildCommand(uint8_t command, uint8_t data1, uint8_t data2) const = 0;
    virtual bool parseForError(const QByteArray& data) const = 0;
    virtual QString type() const = 0;

    // Handshake
    virtual uint8_t getHandshakeCommand() const = 0;
    virtual QByteArray buildHandshakeCommand() const = 0;
    virtual bool isValidHandshakeResponse(const QByteArray &response) const = 0;
    virtual QString parseDeviceType(const QByteArray &response) const = 0;

    // Speed
    virtual QByteArray buildSetBaudRateCommand(uint32_t baud) const = 0;
    virtual bool parseBaudRateResponse(const QByteArray& data) const = 0;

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