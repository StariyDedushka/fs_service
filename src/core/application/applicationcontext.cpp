#include "applicationcontext.h"
#include "exportdatafrombytes.h"
#include "exportcsv.h"
#include "logging.h"
#include "applicationconfiguration.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "serialmanagerfactory.h"
#include "databasemanager.h"
#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent)
    : QObject(parent)
{
    loggerPtr       = std::make_unique<Logger>();
    deviceInfoPtr   = DeviceInfoStorage::instance();
    configPtr       = std::make_unique<ApplicationConfiguration>();
    csvExporterPtr  = std::make_unique<ExportCSV>();
    serial1xxPtr    = std::make_unique<Serial1xxManager>();
    serialSi3kPtr   = std::make_unique<SerialSi3kManager>();
    serialFactory   = std::make_unique<SerialManagerFactory>();
    dbPtr           = std::make_unique<DatabaseManager>();
    jsBridge        = std::make_unique<DataBridge>(this, dbPtr.get(), deviceInfoPtr);
    
    initializeQmlTypes();

    if (serialFactory) {
        serialFactory->registerManager("si3k", serialSi3kPtr.get());
        serialFactory->registerManager("1xx", serial1xxPtr.get());
    }
    // QTimer::singleShot(1000, this, [this]() {
    //     QVector<Data::LogPoint> testData;
    //     for (int i = 0; i < 10; i++) {
    //         Data::LogPoint point;
    //         point.timestamp = QDateTime::currentDateTime().addSecs(-i * 60);
    //         point.tempC = 20.0 + (i * 0.5);
    //         point.outofbounds = false;
    //         testData.append(point);
    //     }
    //     dbPtr->saveData(testData);
    //     qDebug() << "Test data inserted";
    // });
    initConnections();
}

ApplicationContext::~ApplicationContext() {
    delete deviceInfoPtr;
}

void ApplicationContext::registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context) {
    m_engine = &engine;
    engine.rootContext()->setContextProperty("cppWebChannel", &context.webCh);
    engine.rootContext()->setContextProperty("appContext", &context);
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    engine.loadFromModule("fs_service.UI", "Main");
    // engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
}

void ApplicationContext::initializeQmlTypes() {
    qmlRegisterType<TableModelIntervals>("fs_service.ViewModels", 1, 0, "TableModelIntervals");
    qmlRegisterType<TableModelViolations>("fs_service.ViewModels", 1, 0, "TableModelViolations");
    qmlRegisterType<SerialSi3kManager>("fs_service.Serial", 1, 0, "Si3kManager");
    qmlRegisterType<Serial1xxManager>("fs_service.Serial", 1, 0, "Si1xxManager");
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "DeviceInfo", deviceInfoPtr);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialFactory", serialFactory.get());
    
    setupDataBridge();
}

void ApplicationContext::initConnections() {
    connect(serialSi3kPtr.get(), &SerialSi3kManager::logDataReady, dbPtr.get(), &DatabaseManager::saveData);
    connect(dbPtr.get(), &DatabaseManager::dbChanged, jsBridge.get(), &DataBridge::onDbChanged);
    connect(dbPtr.get(), &DatabaseManager::dataPeriodChanged, jsBridge.get(), &DataBridge::onDbChanged);
    connect(deviceInfoPtr, &DeviceInfoStorage::controlRangesChanged, jsBridge.get(), &DataBridge::getControlRanges);
    connect(serialSi3kPtr.get(), &SerialSi3kManager::logsReadStarted, dbPtr.get(), &DatabaseManager::onConnectStarted, Qt::DirectConnection);
    connect(serialSi3kPtr.get(), &SerialSi3kManager::controlRangeReadFinished, deviceInfoPtr, &DeviceInfoStorage::setControlRange);
}

void ApplicationContext::setupDataBridge() {
    // Регистрируем в QWebChannel для доступа из JavaScript
    webCh.registerObject("dataBridge", jsBridge.get());
}
