#ifndef SERIALPROXY_H
#define SERIALPROXY_H

#include "abstractserialmanager.h"
#include "logging.h"

// serialsignalproxy.h
class SerialSignalProxy : public QObject {
    Q_OBJECT
    QML_ELEMENT
public:
    explicit SerialSignalProxy(QObject* parent = nullptr) : QObject(parent) {}
     void connectTo(AbstractSerialManager* manager) {
         if (m_current)
            disconnect(m_current, nullptr, this, nullptr);
        m_current = manager;
        if (!manager) return;
        qDebug() << "connectTo called, manager thread:" << manager->thread()
                 << "this thread:" << this->thread(); // <-- добавь
        connect(manager, &AbstractSerialManager::timezoneReadFinished,
                this, &SerialSignalProxy::timezoneReadFinished);
        connect(manager, &AbstractSerialManager::snReadFinished,
                this, &SerialSignalProxy::snReadFinished);
        connect(manager, &AbstractSerialManager::fwVersionReadFinished,
                this, &SerialSignalProxy::fwVersionReadFinished);
        connect(manager, &AbstractSerialManager::inspectionsReadFinished,
                this, &SerialSignalProxy::inspectionsReadFinished);
        connect(manager, &AbstractSerialManager::controlRangeReadFinished,
                this, &SerialSignalProxy::controlRangeReadFinished);
        connect(manager, &AbstractSerialManager::logsReadFinished,
                this, &SerialSignalProxy::logsReadFinished);
<<<<<<< HEAD
<<<<<<< HEAD
        connect(manager, &ISerialManager::failedToConnect,
                this, &SerialSignalProxy::failedToConnect);
<<<<<<< HEAD
        connect(manager, &ISerialManager::startDelayReadFinished,
                this, &SerialSignalProxy::startDelayReadFinished);
        connect(manager, &ISerialManager::measureIntervalReadFinished,
                this, &SerialSignalProxy::measureIntervalReadFinished);
=======
        // connect(manager, &ISerialManager::startDelayReadFinished,
        //         this, &SerialSignalProxy::startDelayReadFinished);
        // connect(manager, &ISerialManager::intervalReadFinished,
        //         this, &SerialSignalProxy::intervalReadFinished);
>>>>>>> dev1
=======
        connect(manager, &ISerialManager::startDelayReadFinished,
                this, &SerialSignalProxy::startDelayReadFinished);
        connect(manager, &ISerialManager::intervalReadFinished,
                this, &SerialSignalProxy::intervalReadFinished);
>>>>>>> dev1
=======
        connect(manager, &AbstractSerialManager::startDelayReadFinished,
                this, &SerialSignalProxy::startDelayReadFinished);
        connect(manager, &AbstractSerialManager::intervalReadFinished,
                this, &SerialSignalProxy::intervalReadFinished);
>>>>>>> dev1
        qDebug() << "failedToConnect connection type:"
              << (manager->thread() != this->thread() ? "Queued" : "Direct");
    }

 public slots:
    void onDeviceFoundProxy(const QString& id) {
        qDebug() << "SerialSignalProxy::onDeviceFoundProxy called:" << id;
        emit deviceFound(id);
    }

signals:
    void timezoneReadFinished();
    void snReadFinished(const QString& sn);
    void fwVersionReadFinished(const QString& fwVersion);
    void inspectionsReadFinished();
    void controlRangeReadFinished(const QString& field, int min, int max);
    void logsReadFinished();
    void failedToConnect();
<<<<<<< HEAD
<<<<<<< HEAD
<<<<<<< HEAD
    void startDelayReadFinished();
    void measureIntervalReadFinished();
=======
    void deviceFound(const QString& id);
    void startDelayReadFinished(int minutes);
    void intervalReadFinished(int minutes);
>>>>>>> dev1
=======
    void deviceFound(const QString& id);
    void startDelayReadFinished();
    void intervalReadFinished();
>>>>>>> dev1
=======
    void deviceFound(const QString& id);
    void startDelayReadFinished();
    void intervalReadFinished();
>>>>>>> dev1

private:
    AbstractSerialManager* m_current = nullptr;
};

#endif
