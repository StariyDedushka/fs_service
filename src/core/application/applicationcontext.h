#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>
#include <QtWebChannel/QWebChannel>
#include "../services/serial/serialsi3kmanager.h"
#include "../services/serial/serial1xxmanager.h"
#include "iserialmanager.h"
#include "databasemanager.h"
#include "databridge.h"
#include <QThread>

class ExportDataFromBytes;
class ExportCSV;
class Journal;
class ApplicationConfiguration;
class DeviceInfoStorage;
class Logger;
class TableModelIntervals;
class SerialManagerFactory;
class DatabaseManager;
class DataBridge;

class ApplicationContext : public QObject {

    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(ISerialManager* serialSi3kMgr READ serialSi3k CONSTANT FINAL)
    Q_PROPERTY(ISerialManager* serial1xxMgr READ serial1xx CONSTANT FINAL)
    Q_PROPERTY(DataBridge* dataBridge READ dataBridge CONSTANT FINAL)
    Q_PROPERTY(DatabaseManager* dbManager READ database CONSTANT FINAL)

public:
    ApplicationContext(QObject *parent = nullptr);
    ~ApplicationContext();
    
    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);

    ApplicationConfiguration *config() const { return configPtr.get(); }
    ExportCSV *csvExporter() const { return csvExporterPtr.get(); }
    Logger *logger() const { return loggerPtr.get(); }
    DeviceInfoStorage *deviceInfo() const { return deviceInfoPtr; }
    ISerialManager *serial1xx() const { return serial1xxPtr.get(); }
    ISerialManager *serialSi3k() const { return serialSi3kPtr.get(); }
    DatabaseManager *database() const { return dbPtr.get(); }
    DataBridge *dataBridge() const { return jsBridge.get(); }
    QWebChannel *webChannel() { return &webCh; }

    void initializeQmlTypes();
    void setSerialFactory(SerialManagerFactory *factory);
    void init();
    void setupDataBridge();

signals:
    void bridgeCreated();

private:
    void initConnections();
    
    DeviceInfoStorage *deviceInfoPtr;
    std::unique_ptr<ApplicationConfiguration> configPtr;
    std::unique_ptr<Logger> loggerPtr;
    std::unique_ptr<ExportCSV> csvExporterPtr;
    std::unique_ptr<Serial1xxManager> serial1xxPtr;
    std::unique_ptr<SerialSi3kManager> serialSi3kPtr;
    std::unique_ptr<SerialManagerFactory> serialFactory;
    std::unique_ptr<DatabaseManager> dbPtr;
    std::unique_ptr<DataBridge> jsBridge;
    QWebChannel webCh;
    QQmlApplicationEngine *m_engine;
};

#endif
