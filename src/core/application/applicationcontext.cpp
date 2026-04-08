#include "applicationcontext.h"
<<<<<<< HEAD
#include "exportdatafrombytes.h"
#include "exporttable.h"
=======
// #include "exportdatafrombytes.h"
>>>>>>> dev1
#include "logging.h"
#include "applicationconfiguration.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "serialmanagerdispatcher.h"
<<<<<<< HEAD
=======
#include "exportersignalproxy.h"
>>>>>>> dev1
#include "daemoncore.h"
#include "serialsignalproxy.h"
#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent, bool daemonMode)
    : QObject(parent)
    , daemonMode(daemonMode)
{
    logger        	 = std::make_unique<Logger>();
    si3kInfo      	 = std::make_unique<Si3kInfoStorage>();
    info1xx       	 = std::make_unique<InfoStorage1xx>();
    serialDispatcher = std::make_unique<SerialManagerDispatcher>();
    infoDispatcher   = std::make_unique<DeviceInfoDispatcher>(serialDispatcher.get());
    config        	 = std::make_unique<ApplicationConfiguration>(infoDispatcher.get());

<<<<<<< HEAD
    csvExporterPtr   = std::make_unique<ExportTable>();
    serial1xxPtr     = std::make_unique<Serial1xxManager>(info1xxPtr.get());
    serialSi3kPtr    = std::make_unique<SerialSi3kManager>(si3kInfoPtr.get());
=======
    exportTable1xx   = std::make_unique<ExportTable1xx>();
    exportTable2xx   = std::make_unique<ExportTable2xx>();
    exportTableSi3k  = std::make_unique<ExportTableSi3k>();
    exportDispatcher = std::make_unique<ExportDispatcher>();
    exporterProxy	 = std::make_unique<ExporterSignalProxy>();

    serial1xx     	 = std::make_unique<Serial1xxManager>(info1xx.get());
    serialSi3k    	 = std::make_unique<SerialSi3kManager>(si3kInfo.get());
>>>>>>> dev1
    jsBridge         = std::make_unique<DataBridge>(this);
    serialProxy      = std::make_unique<SerialSignalProxy>(this);

    serialThread = new QThread(this);
    serial1xx.get()->moveToThread(serialThread);
    serialSi3k.get()->moveToThread(serialThread);
    connect(serialThread, &QThread::finished, serial1xx.get(), &QObject::deleteLater);
    connect(serialThread, &QThread::finished, serialSi3k.get(), &QObject::deleteLater);
    serialThread->start();


    if (serialDispatcher) {
        serialDispatcher->registerManager("si3k", serialSi3k.get());
        serialDispatcher->registerManager("1xx", serial1xx.get());
    }
    if(infoDispatcher) {
        infoDispatcher->registerStorage("si3k", si3kInfo.get());
        infoDispatcher->registerStorage("1xx", info1xx.get());
    }
    if(exportDispatcher) {
        exportDispatcher->registerExporter("si3k", exportTableSi3k.get());
        exportDispatcher->registerExporter("1xx", exportTable1xx.get());
        exportDispatcher->registerExporter("2xx", exportTable2xx.get());
    }

    if(!daemonMode)
        initializeQmlTypes();
    else
        daemon = std::make_unique<DaemonCore>(serialDispatcher.get(), this);

    initConnections();
}

ApplicationContext::~ApplicationContext() {
    // Отключаем все соединения с serialThread
    disconnect(serialThread, nullptr, nullptr, nullptr);

    // Выполняем очистку в потоке serialThread
    if (serialThread->isRunning()) {
        // Убедимся, что порты закрыты в их потоке
<<<<<<< HEAD
        QMetaObject::invokeMethod(serial1xxPtr.get(), [this]() {
            serial1xxPtr->closeSerialPort();
        }, Qt::BlockingQueuedConnection);

        QMetaObject::invokeMethod(serialSi3kPtr.get(), [this]() {
            serialSi3kPtr->closeSerialPort();
=======
        QMetaObject::invokeMethod(serial1xx.get(), [this]() {
            serial1xx->closeSerialPort();
        }, Qt::BlockingQueuedConnection);

        QMetaObject::invokeMethod(serialSi3k.get(), [this]() {
            serialSi3k->closeSerialPort();
>>>>>>> dev1
        }, Qt::BlockingQueuedConnection);
    }

    serialThread->quit();
    serialThread->wait();
    delete m_engine;
    delete serialThread;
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
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialDispatcher", serialDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialProxy", serialProxy.get());
<<<<<<< HEAD
    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "CsvGenerator", csvExporterPtr.get());
    qmlRegisterUncreatableType<IInfoStorage>("fs_service.Storage", 1, 0, "IInfoStorage", "Interface");
=======
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "TableExporterProxy", exporterProxy.get());
    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "TableExportDispatcher", exportDispatcher.get());
    qmlRegisterUncreatableType<AbstractInfoStorage>("fs_service.Storage", 1, 0, "AbstractInfoStorage", "Interface");
>>>>>>> dev1

    setupDataBridge();
}

void ApplicationContext::initConnections() {
    connect(serialDispatcher.get(), &SerialManagerDispatcher::deviceFound,
            serialProxy.get(), &SerialSignalProxy::deviceFound);
<<<<<<< HEAD
<<<<<<< HEAD
=======
    connect(serialDispatcher.get(), &SerialManagerDispatcher::failedToConnect,
            serialProxy.get(), &SerialSignalProxy::failedToConnect);
>>>>>>> dev1

    // Диапазоны с устройства → хранилища
    connect(serialSi3kPtr.get(), &SerialSi3kManager::controlRangeReadFinished,
            si3kInfoPtr.get(), &IInfoStorage::setControlRange, Qt::QueuedConnection);
    connect(serialSi3kPtr.get(), &SerialSi3kManager::snReadFinished,
            si3kInfoPtr.get(), &IInfoStorage::setSn, Qt::QueuedConnection);
    connect(serialSi3kPtr.get(), &SerialSi3kManager::logDataReady,
            si3kInfoPtr.get(), &IInfoStorage::setLogData);
    connect(si3kInfoPtr.get(), &IInfoStorage::logsDataChanged,
            jsBridge.get(), &DataBridge::onLogDataReady);
    connect(si3kInfoPtr.get(), &IInfoStorage::controlRangesChanged,
            jsBridge.get(), &DataBridge::onControlRangeReady);
=======
    connect(serialDispatcher.get(), &SerialManagerDispatcher::failedToConnect,
            serialProxy.get(), &SerialSignalProxy::failedToConnect);

    // Диапазоны с устройства → хранилища
    for (const auto& exporterId : exportDispatcher->availableExporters()) {
        AbstractExportTable *exporter = exportDispatcher->getExporter(exporterId);
        connect(infoDispatcher.get(), &DeviceInfoDispatcher::activeStorageChanged,
                exporter, &AbstractExportTable::onStorageChanged);
    }

    if(!serialDispatcher->availableManagers().isEmpty()) {
        for(const auto& managerId : serialDispatcher->availableManagers()) {
            const auto manager = serialDispatcher->getManager(managerId);
            const auto infoStorage = infoDispatcher->getStorage(managerId);

            connect(manager, 		&AbstractSerialManager::controlRangeReadFinished,
                    jsBridge.get(),	&DataBridge::onControlRangeReady, Qt::QueuedConnection);
            connect(manager,		&AbstractSerialManager::controlRangeReadFinished,
                    infoStorage, 	&AbstractInfoStorage::setControlRange, Qt::QueuedConnection);
            connect(manager, 		&AbstractSerialManager::snReadFinished,
                    infoStorage, 	&AbstractInfoStorage::setSn, Qt::QueuedConnection);
            connect(manager, 		&AbstractSerialManager::logDataReady,
                    infoStorage, 	&AbstractInfoStorage::setLogData);

        }
    }
    connect(si3kInfo.get(),  &AbstractInfoStorage::logsDataChanged,
            jsBridge.get(),  &DataBridge::onLogDataReady);
    connect(info1xx.get(),   &AbstractInfoStorage::logsDataChanged,
            jsBridge.get(),  &DataBridge::onLogDataReady);
>>>>>>> dev1

    // Смена активного хранилища
    connect(serialDispatcher.get(), &SerialManagerDispatcher::activeManagerChanged,
            this, [this]() {
                infoDispatcher->setActiveStorage(serialDispatcher->activeManagerType());
                exportDispatcher->setActiveExporter(serialDispatcher->activeManagerType());
                exporterProxy->connectTo(exportDispatcher->activeExporter());
                serialProxy->connectTo(serialDispatcher->activeManager());
            });
<<<<<<< HEAD
    connect(serialDispatcher.get(), &SerialManagerDispatcher::deviceFound,
            serialProxy.get(), &SerialSignalProxy::onDeviceFoundProxy);
<<<<<<< HEAD
    connect(serialSi3kPtr.get(), &SerialSi3kManager::logDataReady,
            jsBridge.get(), &DataBridge::onLogDataReady, Qt::QueuedConnection);
=======
    connect(infoDispatcher.get(), &DeviceInfoDispatcher::activeStorageChanged,
            csvExporterPtr.get(), &ExportTable::onStorageChanged);
>>>>>>> dev1


=======
>>>>>>> dev1
}

void ApplicationContext::setupDataBridge() {
    // Регистрируем в QWebChannel для доступа из JavaScript
    webCh.registerObject("dataBridge", jsBridge.get());
}
