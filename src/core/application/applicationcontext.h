#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>
#include <QtWebChannel/QWebChannel>
#include "serialsi3kmanager.h"
#include "serial1xxmanager.h"
#include "abstractserialmanager.h"
#include "abstractinfostorage.h"
#include "abstractexporttable.h"
#include "si3kstorage.h"
#include "1xxstorage.h"
#include "databridge.h"
#include "exporttable1xx.h"
#include "exporttable2xx.h"
#include "exporttablesi3k.h"
#include <QThread>

class ExportDataFromBytes;
class Journal;
class ApplicationConfiguration;
class DeviceInfoDispatcher;
class Logger;
class TableModelIntervals;
class SerialManagerDispatcher;
class DataBridge;
class DaemonCore;
class SerialSignalProxy;


class ApplicationContext : public QObject {

    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(AbstractSerialManager* serialSi3kMgr READ serialSi3k CONSTANT FINAL)
    Q_PROPERTY(AbstractSerialManager* serial1xxMgr READ serial1xx CONSTANT FINAL)
    Q_PROPERTY(AbstractInfoStorage* si3kInfo READ infoSi3k CONSTANT FINAL)
    Q_PROPERTY(AbstractInfoStorage* info1xx READ info1xx CONSTANT FINAL)
    Q_PROPERTY(DataBridge* dataBridge READ dataBridge CONSTANT FINAL)

public:
    ApplicationContext(QObject *parent = nullptr, bool daemonMode = false);
    ~ApplicationContext();
    
    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);

    // ApplicationConfiguration *config()   const { return configPtr.get(); }
    // Logger *logger()                     const { return loggerPtr.get(); }
    // AbstractSerialManager *serial1xx()          const { return serial1xxPtr.get(); }
    // AbstractSerialManager *serialSi3k()         const { return serialSi3kPtr.get(); }
    // AbstractInfoStorage *infoSi3k()             const { return si3kInfoPtr.get(); }
    // AbstractInfoStorage *info1xx()              const  { return info1xxPtr.get(); }
    // DataBridge *dataBridge()             const { return jsBridge.get(); }
    // QWebChannel *webChannel()                  { return &webCh; }
    // DaemonCore *daemonCore()             const { return daemonPtr.get(); }

    void initializeQmlTypes();
    void setSerialFactory(SerialManagerDispatcher *factory);
    void init();
    void setupDataBridge();

signals:
    void bridgeCreated();

private:
    void initConnections();
    
    std::unique_ptr<Si3kInfoStorage> si3kInfoPtr;
    std::unique_ptr<InfoStorage1xx> info1xxPtr;
    std::unique_ptr<ApplicationConfiguration> configPtr;
    std::unique_ptr<Logger> loggerPtr;
    std::unique_ptr<ExportTableSi3k> exportTableSi3k;
    std::unique_ptr<ExportTable1xx> exportTable1xx;
    std::unique_ptr<ExportTable2xx> exportTable2xx;

    std::unique_ptr<Serial1xxManager> serial1xxPtr;
    std::unique_ptr<SerialSi3kManager> serialSi3kPtr;
    std::unique_ptr<SerialManagerDispatcher> serialDispatcher;
    std::unique_ptr<SerialSignalProxy> serialProxy;

    std::unique_ptr<DataBridge> jsBridge;
    std::unique_ptr<DaemonCore> daemonPtr;
    std::unique_ptr<DeviceInfoDispatcher> infoDispatcher;

    QWebChannel webCh;
    QQmlApplicationEngine *m_engine;
    QThread *serialThread;
    bool daemonMode = false;
};

#endif
