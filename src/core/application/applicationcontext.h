#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>
#include <QtWebChannel/QWebChannel>
#include "serialsi3kmanager.h"
#include "serial1xxmanager.h"
#include "iserialmanager.h"
#include "iinfostorage.h"
#include "si3kstorage.h"
#include "1xxstorage.h"
#include "databasemanager.h"
#include "databridge.h"
#include <QThread>

class ExportDataFromBytes;
class ExportCSV;
class Journal;
class ApplicationConfiguration;
class DeviceInfoDispatcher;
class Logger;
class TableModelIntervals;
class SerialManagerDispatcher;
class DatabaseManager;
class DataBridge;
class DaemonCore;
class SerialSignalProxy;


class ApplicationContext : public QObject {

    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(ISerialManager* serialSi3kMgr READ serialSi3k CONSTANT FINAL)
    Q_PROPERTY(ISerialManager* serial1xxMgr READ serial1xx CONSTANT FINAL)
    Q_PROPERTY(IInfoStorage* si3kInfo READ infoSi3k CONSTANT FINAL)
    Q_PROPERTY(IInfoStorage* info1xx READ info1xx CONSTANT FINAL)
    Q_PROPERTY(DataBridge* dataBridge READ dataBridge CONSTANT FINAL)
    Q_PROPERTY(DatabaseManager* dbManager READ database CONSTANT FINAL)

public:
    ApplicationContext(QObject *parent = nullptr, bool daemonMode = false);
    ~ApplicationContext();
    
    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);

    ApplicationConfiguration *config()   const { return configPtr.get(); }
    ExportCSV *csvExporter()             const { return csvExporterPtr.get(); }
    Logger *logger()                     const { return loggerPtr.get(); }
    ISerialManager *serial1xx()          const { return serial1xxPtr.get(); }
    ISerialManager *serialSi3k()         const { return serialSi3kPtr.get(); }
    IInfoStorage *infoSi3k()             const { return si3kInfoPtr.get(); }
    IInfoStorage *info1xx()              const  { return info1xxPtr.get(); }
    DatabaseManager *database()          const { return dbPtr.get(); }
    DataBridge *dataBridge()             const { return jsBridge.get(); }
    QWebChannel *webChannel()                  { return &webCh; }
    DaemonCore *daemonCore()             const { return daemonPtr.get(); }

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
    std::unique_ptr<ExportCSV> csvExporterPtr;
    std::unique_ptr<Serial1xxManager> serial1xxPtr;
    std::unique_ptr<SerialSi3kManager> serialSi3kPtr;
    std::unique_ptr<SerialManagerDispatcher> serialDispatcher;
    std::unique_ptr<DatabaseManager> dbPtr;
    std::unique_ptr<DataBridge> jsBridge;
    std::unique_ptr<DaemonCore> daemonPtr;
    std::unique_ptr<DeviceInfoDispatcher> infoDispatcher;
    std::unique_ptr<SerialSignalProxy> serialProxy;

    QWebChannel webCh;
    QQmlApplicationEngine *m_engine;
    QThread *serialThread;
    bool daemonMode = false;
};

#endif
