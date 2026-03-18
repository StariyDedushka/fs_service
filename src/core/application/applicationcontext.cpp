#include "applicationcontext.h"
#include "exportdatafrombytes.h"
#include "exportcsv.h"
#include "logging.h"
#include "applicationconfiguration.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "serialmanagerdispatcher.h"
#include "databasemanager.h"
#include "daemoncore.h"
#include "serialsignalproxy.h"
#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent, bool daemonMode)
    : QObject(parent)
    , daemonMode(daemonMode)
{
    loggerPtr        = std::make_unique<Logger>();
    si3kInfoPtr      = std::make_unique<Si3kInfoStorage>();
    info1xxPtr       = std::make_unique<InfoStorage1xx>();
    serialDispatcher = std::make_unique<SerialManagerDispatcher>();
    infoDispatcher   = std::make_unique<DeviceInfoDispatcher>(serialDispatcher.get());
    configPtr        = std::make_unique<ApplicationConfiguration>(infoDispatcher.get());

    csvExporterPtr   = std::make_unique<ExportCSV>(infoDispatcher.get());
    serial1xxPtr     = std::make_unique<Serial1xxManager>(info1xxPtr.get());
    serialSi3kPtr    = std::make_unique<SerialSi3kManager>(si3kInfoPtr.get());
    dbPtr            = std::make_unique<DatabaseManager>();
    jsBridge         = std::make_unique<DataBridge>(this, dbPtr.get(), infoDispatcher.get());
    serialProxy      = std::make_unique<SerialSignalProxy>(this);

    dbPtr->setDispatcher(infoDispatcher.get());
    serialThread = new QThread(this);
    serial1xxPtr.get()->moveToThread(serialThread);
    serialSi3kPtr.get()->moveToThread(serialThread);
    connect(serialThread, &QThread::finished, serial1xxPtr.get(), &QObject::deleteLater);
    connect(serialThread, &QThread::finished, serialSi3kPtr.get(), &QObject::deleteLater);
    serialThread->start();


    if (serialDispatcher) {
        serialDispatcher->registerManager("si3k", serialSi3kPtr.get());
        serialDispatcher->registerManager("1xx", serial1xxPtr.get());
    }
    if(infoDispatcher) {
        infoDispatcher->registerStorage("si3k", si3kInfoPtr.get());
        infoDispatcher->registerStorage("1xx", info1xxPtr.get());
    }

    if(!daemonMode)
        initializeQmlTypes();
    else
        daemonPtr = std::make_unique<DaemonCore>(serialDispatcher.get(), this);

    initConnections();
}

ApplicationContext::~ApplicationContext() {
    serialThread->quit();
    serialThread->wait();
}

void ApplicationContext::registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context) {
    m_engine = &engine;
    if(!daemonMode) {
        engine.rootContext()->setContextProperty("cppWebChannel", &context.webCh);
        engine.rootContext()->setContextProperty("appContext", &context);
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule("fs_service.UI", "Main");
    }
}

void ApplicationContext::initializeQmlTypes() {
    qmlRegisterType<TableModelIntervals>("fs_service.ViewModels", 1, 0, "TableModelIntervals");
    qmlRegisterType<TableModelViolations>("fs_service.ViewModels", 1, 0, "TableModelViolations");
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "DeviceInfo", infoDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialFactory", serialDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialProxy", serialProxy.get());
    qmlRegisterUncreatableType<IInfoStorage>("fs_service.Storage", 1, 0, "IInfoStorage", "Interface");

    setupDataBridge();
}

void ApplicationContext::initConnections() {
    // База данных
    connect(dbPtr.get(), &DatabaseManager::dbChanged,
            jsBridge.get(), &DataBridge::onDbChanged);
    connect(dbPtr.get(), &DatabaseManager::dataPeriodChanged,
            jsBridge.get(), &DataBridge::onDbChanged);
    connect(dbPtr.get(), &DatabaseManager::snChanged,
            si3kInfoPtr.get(), &IInfoStorage::setSn);
    connect(dbPtr.get(), &DatabaseManager::snChanged,
            info1xxPtr.get(), &IInfoStorage::setSn);

    connect(serialDispatcher.get(), &SerialManagerDispatcher::deviceFound,
            serialProxy.get(), &SerialSignalProxy::deviceFound);
    // Данные с устройства → база данных
    connect(serialSi3kPtr.get(), &SerialSi3kManager::logDataReady,
            dbPtr.get(), &DatabaseManager::saveData);
    connect(serialSi3kPtr.get(), &SerialSi3kManager::logsReadStarted,
            dbPtr.get(), &DatabaseManager::onConnectStarted);

    // Диапазоны с устройства → хранилища
    connect(serialSi3kPtr.get(), &SerialSi3kManager::controlRangeReadFinished,
            si3kInfoPtr.get(), &IInfoStorage::setControlRange, Qt::QueuedConnection);
    connect(serialSi3kPtr.get(), &SerialSi3kManager::snReadFinished,
            si3kInfoPtr.get(), &IInfoStorage::setSn, Qt::QueuedConnection);

    // Смена активного хранилища
    connect(serialDispatcher.get(), &SerialManagerDispatcher::activeManagerChanged,
            this, [this]() {
                infoDispatcher->setActiveStorage(serialDispatcher->activeManagerType());
                serialProxy->connectTo(serialDispatcher->activeManager());
            });
    connect(serialDispatcher.get(), &SerialManagerDispatcher::deviceFound,
            serialProxy.get(), &SerialSignalProxy::onDeviceFoundProxy);
    connect(dbPtr.get(), &DatabaseManager::deviceChanged,
            infoDispatcher.get(), &DeviceInfoDispatcher::setActiveStorage);

    // Смена активного хранилища → база данных
    connect(infoDispatcher.get(), &DeviceInfoDispatcher::activeStorageChanged,
            dbPtr.get(), &DatabaseManager::setActiveStorage);

}

void ApplicationContext::setupDataBridge() {
    // Регистрируем в QWebChannel для доступа из JavaScript
    webCh.registerObject("dataBridge", jsBridge.get());
}
