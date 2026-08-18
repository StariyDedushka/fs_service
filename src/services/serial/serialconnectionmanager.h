// serialconnectionmanager.h
#ifndef SERIALCONNECTIONMANAGER_H
#define SERIALCONNECTIONMANAGER_H

#include <QByteArray>
#include <QString>
#include <functional>
#include "abstractserialprotocol.h"
#include "serialtransport.h"
#include "data_structures.h"

/**
 * @brief Owns the "find/open/close/hold a physical connection" and baud-rate-juggling
 * logic that used to bulk out SerialManager. Not a QObject and has no signals of its
 * own on purpose: SerialManager calls into it synchronously (same thread) and is the
 * one that actually emits deviceFound/disconnected/failedToConnect/deviceStateRead —
 * its public API and every existing signal connection elsewhere in the app
 * (SerialProtocolDispatcher, DeviceStatus) are completely unchanged by this split.
 * Having this class also emit its own signals would just relocate the same "someone has
 * to relay this" problem this refactor removed from SerialProtocolDispatcher.
 *
 * Non-owning: transport and protocol both belong to SerialManager. The protocol
 * accessor is a callback (not a stored pointer) because the active protocol can be
 * swapped at runtime by SerialProtocolDispatcher::setActiveProtocol().
 */
class SerialConnectionManager
{
public:
    struct IdentifyResult {
        bool success = false;
        QString deviceType;
        Device::DeviceState state = Device::NOP;
    };

    struct ScanResult {
        bool found = false;
        QString deviceType;
        QString port;
        Device::DeviceState state = Device::NOP;
    };

    SerialConnectionManager(SerialTransport *transport,
                            std::function<AbstractSerialProtocol*()> protocolAccessor,
                            std::function<QByteArray(const QByteArray&, int, int)> requestData);

    bool isConnected() const { return m_transport && m_transport->isOpen(); }

    // Tries every available serial port in turn, opening + handshaking each one.
    ScanResult autoSearchComPorts();
    // Handshakes on whatever port is already open (no scanning) — used by the manual
    // connect path.
    IdentifyResult identifyDevice();

    // 9600 is the standard speed for everything except log transfer; always resync the
    // PC side back to it. See SerialManager::readLogs()/closeSerialPort() call sites.
    void resetSpeed();
    void setHighBaudRate();
    bool tryRecoverFromSpeedConflict();

private:
    AbstractSerialProtocol* protocol() const { return m_protocolAccessor ? m_protocolAccessor() : nullptr; }

    SerialTransport *m_transport;
    std::function<AbstractSerialProtocol*()> m_protocolAccessor;
    std::function<QByteArray(const QByteArray&, int, int)> m_requestData;
};

#endif // SERIALCONNECTIONMANAGER_H
