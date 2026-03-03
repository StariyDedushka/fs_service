#ifndef DAEMONCORE_H
#define DAEMONCORE_H

#include <QObject>
#include <QTimer>
#include "serialmanagerdispatcher.h"

class DaemonCore : public QObject {
    Q_OBJECT
public:
    DaemonCore(SerialManagerDispatcher *factory, QObject *parent = nullptr);
    QTimer scanTimer;
    SerialManagerDispatcher *factory;

public slots:
    void scanForDevices();
    void deviceConnected(const QString& device);
    void deviceDisconnected(const QString& device);

private:
    bool connected = false;
};

#endif
