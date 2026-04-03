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
#include "exportdispatcher.h"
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
class ExporterSignalProxy;


class ApplicationContext : public QObject {

    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(DataBridge* dataBridge READ getDataBridge CONSTANT FINAL)

public:
    ApplicationContext(QObject *parent = nullptr, bool daemonMode = false);
    ~ApplicationContext();
    
    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);

    DataBridge *getDataBridge()             		const { return jsBridge.get(); }

    void initializeQmlTypes();
    void setSerialDispatcher(SerialManagerDispatcher *factory);
    void init();
    void setupDataBridge();

signals:
    void bridgeCreated();

private:
    void initConnections();
    
    std::unique_ptr<Si3kInfoStorage> si3kInfo;
    std::unique_ptr<InfoStorage1xx> info1xx;
    std::unique_ptr<ApplicationConfiguration> config;
    std::unique_ptr<Logger> logger;
    std::unique_ptr<ExportTableSi3k> exportTableSi3k;
    std::unique_ptr<ExportTable1xx> exportTable1xx;
    std::unique_ptr<ExportTable2xx> exportTable2xx;
    std::unique_ptr<ExportDispatcher> exportDispatcher;
    std::unique_ptr<ExporterSignalProxy> exporterProxy;

    std::unique_ptr<Serial1xxManager> serial1xx;
    std::unique_ptr<SerialSi3kManager> serialSi3k;
    std::unique_ptr<SerialManagerDispatcher> serialDispatcher;
    std::unique_ptr<SerialSignalProxy> serialProxy;

    std::unique_ptr<DataBridge> jsBridge;
    std::unique_ptr<DaemonCore> daemon;
    std::unique_ptr<DeviceInfoDispatcher> infoDispatcher;

    QWebChannel webCh;
    QQmlApplicationEngine *m_engine;
    QThread *serialThread;
    bool daemonMode = false;
};

#endif
