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
    QString type() const override { return "102"; }

    // Handshake
    uint8_t getHandshakeCommand() const override { return 0x15; }
    QByteArray buildHandshakeCommand() const override;
    bool isValidHandshakeResponse(const QByteArray &response) const override;
    QString parseDeviceType(const QByteArray &response) const override;

    // Speed
    QByteArray buildSetBaudRateCommand(uint32_t baud) const override;
    bool parseBaudRateResponse(const QByteArray& data) const override;


private:
    uint8_t bcdToByte(uint8_t value);
    uint8_t byteToBcd(uint8_t value);
};

#endif // PROTOCOL102_H