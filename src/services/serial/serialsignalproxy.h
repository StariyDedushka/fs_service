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
        connect(manager, &AbstractSerialManager::startDelayReadFinished,
                this, &SerialSignalProxy::startDelayReadFinished);
        connect(manager, &AbstractSerialManager::intervalReadFinished,
                this, &SerialSignalProxy::intervalReadFinished);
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
    void controlRangeReadFinished(Sensors::ReadingType type, int min, int max);
    void logsReadFinished();
    void failedToConnect();
    void deviceFound(const QString& id);
    void startDelayReadFinished();
    void intervalReadFinished();
    void connected();

private:
    AbstractSerialManager* m_current = nullptr;
};

#endif
