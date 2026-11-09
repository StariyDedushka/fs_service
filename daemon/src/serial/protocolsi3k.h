// protocols/si3k/protocolsi3k.h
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
    bool parseForError(const QByteArray& data) const override;
    QString type() const override { return "si3k"; }

    // Handshake
    uint8_t getHandshakeCommand() const override { return 57; }
    QByteArray buildHandshakeCommand() const override;
    bool isValidHandshakeResponse(const QByteArray &response) const override;
    QString parseDeviceType(const QByteArray &response) const override;

    // Speed
    QByteArray buildSetBaudRateCommand(uint32_t baud) const override;
    bool parseBaudRateResponse(const QByteArray& data) const override;
};

#endif // PROTOCOLSI3K_H