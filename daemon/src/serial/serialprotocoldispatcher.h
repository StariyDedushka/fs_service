// serialmanagerdispatcher.h
#ifndef SERIALPROTOCOLDISPATCHER_H
#define SERIALPROTOCOLDISPATCHER_H

#include <QObject>
#include <QMap>
#include <QStringList>
#include <functional>
#include <memory>
#include "abstractserialprotocol.h"
#include "serialmanager.h"

/**
 * @brief The SerialProtocolDispatcher class is needed to swap device communication protocols in runtime
 * @details To communicate with different devices this application uses a generalized SerialManager class
 * that uses protocol classes to interface with the connected device.
 * This class makes sure that a device is found when connected and the correct protocol class is selected
 * for interfacing with the device
 * @see SerialManager
 */
class SerialProtocolDispatcher : public QObject
{
    Q_OBJECT

public:
    // Менеджер создаётся в main() и передаётся сюда по указателю;
    // владение переходит диспетчеру — он удаляет менеджер в своём деструкторе
    explicit SerialProtocolDispatcher(SerialManager *manager,
                                      QObject *parent = nullptr);
    ~SerialProtocolDispatcher();

    QStringList availableProtocols() const { return m_protocolTypes; }
    QString activeProtocol() const { return m_activeProtocol; }
    SerialManager *manager() const { return m_manager; }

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

    void startPollTimer();
    void stopPollTimer();

signals:
    void deviceFound(const QString& device, const QString& port);
    void connected();
    void disconnected();
    void failedToConnect();


private slots:
    void onDeviceFound(const QString &deviceType, const QString& port);
    void onFailedToConnect();

private:
    void connectWithRecovery();
    /**
     * @brief searches for a device trying a new protocol until it receives a valid answer
     */
    void searchNextProtocol();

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
    QStringList m_pendingProtocols;
    // multithreading protection variable
    bool m_isSearching = false;
    QTimer m_pollTimer;


};

#endif // SERIALPROTOCOLDISPATCHER_H
