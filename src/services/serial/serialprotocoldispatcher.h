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
#include "si3ktablehandler.h"

class UnifiedInfoStorage;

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
    Q_PROPERTY(QStringList availableProtocols READ availableProtocols NOTIFY availableProtocolsChanged)
    Q_PROPERTY(QString activeProtocol READ activeProtocol NOTIFY activeProtocolChanged)
    Q_PROPERTY(QString activePort READ activePort NOTIFY activePortChanged)
    Q_PROPERTY(SerialManager* manager READ manager CONSTANT)
    // Q_PROPERTY(Si3kRangeTableHandler* si3kHandler READ si3kHandler CONSTANT)
    QML_ELEMENT
    QML_SINGLETON

public:
    // Менеджер создаётся и владеется в ApplicationContext,
    // диспетчер получает только указатель
    explicit SerialProtocolDispatcher(SerialManager *manager,
                                      Si3kRangeTableHandler *si3kTableHandler,
                                      UnifiedInfoStorage *storage,
                                      QObject *parent = nullptr);
    ~SerialProtocolDispatcher() = default;

    QStringList availableProtocols() const { return m_protocolTypes; }
    QString activeProtocol() const { return m_activeProtocol; }
    QString activePort() const { return m_activePort; }
    // std::shared_ptr<AbstractSerialProtocol> getProtocol { return m_}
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
    /**
     * @brief triggers downloading all data from the connected device
     * @see SerialManager::updateAllData()
     * @see connectToDevice()
     */
    void downloadData();
    Q_INVOKABLE void preloadTableData();
    Q_INVOKABLE void readViolationCounters();
    Q_INVOKABLE void writeDataToTable();
    void onDeviceFound(const QString &deviceType, const QString& port);

signals:
    void availableProtocolsChanged();
    void activeProtocolChanged(const QString &type);
    void activePortChanged(const QString &port);
    void deviceFound(const QString &type);
    void failedToConnect();
    void connected();
    void disconnected();
    void settingsWriteFinished();

    // Прокси-сигналы от менеджера
    void readingStarted();
    void readingFinished();
    void dateTimeReadFinished();
    void controlRangeReadFinished(Sensors::ReadingType type, int min, int max);
    void serialNumberReadFinished(const QString &serialNumber);
    void firmwareVersionReadFinished(const QString &version);
    void logDataReady(const QVector<Data::LogPoint> &data);
    void logsReadFinished();
    void timezoneReadFinished();
    void inspectionDatesReadFinished();
    void startDelayReadFinished();
    void intervalReadFinished();
    void allControlRangesReadFinished();

    void rangeTableReadFinished(const QVector<TableIntervals::RangeTableEntry> &table);
    void rangeTableWriteFinished();

    void violationCountersReady();

private slots:
    void onDisconnected();
    void onFailedToConnect();

private:
    void connectWithRecovery();
    /**
     * @brief searches for a device trying a new protocol until it receives a valid answer
     */
    void searchNextProtocol();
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
    UnifiedInfoStorage *m_storage = nullptr;
    Si3kRangeTableHandler *m_si3kTableHandler = nullptr;

    QMap<QString, std::function<std::unique_ptr<AbstractSerialProtocol>()>> m_protocolFactories;
    QStringList m_protocolTypes;

    QString m_activeProtocol;
    QString m_activePort;
    QStringList m_pendingProtocols;
    // multithreading protection variable
    bool m_isSearching = false;
};

#endif // SERIALPROTOCOLDISPATCHER_H
