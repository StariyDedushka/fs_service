// serialmanagerdispatcher.h
#ifndef SERIALPROTOCOLDISPATCHER_H
#define SERIALPROTOCOLDISPATCHER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QMap>
#include <QStringList>
#include <functional>
#include <memory>
#include "data_structures.h"
#include "abstractserialprotocol.h"
#include "serialmanager.h"

/**
 * @brief The SerialProtocolDispatcher class is needed to swap device communication protocols in runtime
 * @details To communicate with different devices this application uses a generalized SerialManager class
 * that uses protocol classes to interface with the connected device.
 * This class makes sure that a device is found when connected and the correct protocol class is selected
 * for interfacing with the device.
 *
 * Scope is deliberately narrow and stays that way: protocol registry, device discovery
 * (search/connect/retry), and the connection-lifecycle triggers that naturally pair
 * with it (download, close). It is NOT a signal relay — it holds no device-parameter
 * state and proxies none of SerialManager's data-read-finished signals; consumers
 * connect to the real source (SerialManager, Si3kRangeTableHandler) or to DeviceStatus/
 * LogRepository, which already listen to those sources directly. It also does not touch
 * si3k table operations (Si3kTableGateway) — a different worker-thread object that only
 * used to ride along here because this class happened to hold a pointer to it.
 * See docs/claude/serial-architecture-after.md.
 * @see SerialManager
 * @see DeviceStatus
 * @see Si3kTableGateway
 */
class SerialProtocolDispatcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableProtocols READ availableProtocols NOTIFY availableProtocolsChanged)
    Q_PROPERTY(QString activeProtocol READ activeProtocol NOTIFY activeProtocolChanged)
    Q_PROPERTY(QString activePort READ activePort NOTIFY activePortChanged)

    QML_ELEMENT
    QML_SINGLETON

public:
    // Менеджер создаётся и владеется в ApplicationContext,
    // диспетчер получает только указатель
    explicit SerialProtocolDispatcher(SerialManager *manager, QObject *parent = nullptr);
    ~SerialProtocolDispatcher() = default;

    QStringList availableProtocols() const { return m_protocolTypes; }
    QString activeProtocol() const { return m_activeProtocol; }
    QString activePort() const { return m_activePort; }

    void registerProtocolFactory(const QString &type,
                                 std::function<std::unique_ptr<AbstractSerialProtocol>()> factory);

public slots:
    /**
     * @brief set a new protocol as active to interface with a device correctly
     * @param protocol identificator string (si3k, 102, 212)
     */
    void setActiveProtocol(const QString &type);
    /**
     * @brief tries sending the handshake command with all registered protocols to find the currently connected device
     */
    void searchWithAllProtocols();
    /**
     * @brief wrapper made to start searching for an active device
     * @see searchWithAllProtocols()
     */
    void connectToDevice();
    /**
     * @brief closes the serial port
     */
    void closeActivePort();
    /**
     * @brief triggers downloading all data from the connected device
     * @see SerialManager::updateAllData()
     * @see connectToDevice()
     */
    void downloadData();
    void onDeviceFound(const QString &deviceType, const QString& port);

signals:
    void availableProtocolsChanged();
    void activeProtocolChanged(const QString &type);
    void activePortChanged(const QString &port);
    void deviceFound(const QString &type);
    void failedToConnect();
    void connected();
    void disconnected();

    // The only "operation in progress" signals kept here: they report directly on
    // downloadData(), which this class triggers. Per-field read-finished signals do
    // NOT belong here — see DeviceStatus/LogRepository for those.
    void readingStarted();
    void readingFinished();
    void logsReadFinished();
    void logsReadFailed();

private slots:
    void onDisconnected();
    void onFailedToConnect();

private:
    // Used only by connectToDevice()'s "already know the protocol" path (reconnect,
    // not a fresh multi-protocol search) -- searchWithAllProtocols() does its own
    // full port x protocol scan in a single worker-thread call instead.
    void connectWithRecovery();
    /**
     * @brief this class is wrapping and controlling the serial manager class including routing signals through itself
     */
    void connectManagerSignals();
    /**
     * @brief creates a new protocol type, used in the ApplicationContext class to fill the available protocols list
     * @param type of protocol that will be used every time you need to call a specific protocol
     * @return returns a smart pointer with the newly created protocol
     */
    std::unique_ptr<AbstractSerialProtocol> createProtocol(const QString &type);

    // Ownership is in the ApplicationContext class
    SerialManager *m_manager = nullptr;

    QMap<QString, std::function<std::unique_ptr<AbstractSerialProtocol>()>> m_protocolFactories;
    QStringList m_protocolTypes;

    QString m_activeProtocol;
    QString m_activePort;
    // Guards against searchWithAllProtocols() being re-entered while a previous
    // worker-thread scan is still in flight.
    bool m_isSearching = false;
    // Mirrors connection state on the main thread, kept in sync purely by this
    // class's own already-queued signal handlers (onDeviceFound/onDisconnected/
    // onFailedToConnect) -- exists so downloadData() never has to read
    // m_manager->isConnected() directly. That used to be an unsynchronized
    // cross-thread read (m_manager lives on the worker thread, downloadData() is
    // called from an arbitrary-timing UI click with no synchronizing event between
    // the two threads at that point) -- a stale read there silently routed
    // downloadData() into connectToDevice() instead of updateAllData() after a
    // reconnect, so logsReadFinished() never fired and Journals/Charts never
    // re-enabled. See docs/claude/device-session.md.
    bool m_connected = false;
};

#endif // SERIALPROTOCOLDISPATCHER_H
