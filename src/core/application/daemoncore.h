#ifndef DAEMONCORE_H
#define DAEMONCORE_H

#include <QObject>
#include <QTimer>
#include "serialprotocoldispatcher.h"

class DaemonCore : public QObject {
    Q_OBJECT
public:
    DaemonCore(SerialProtocolDispatcher *factory, QObject *parent = nullptr);
    QTimer scanTimer;
    SerialProtocolDispatcher *factory;

public slots:
    void scanForDevices();
    void deviceConnected(const QString& device);
    void deviceDisconnected(const QString& device);

private:
    bool connected = false;
};

#endif
