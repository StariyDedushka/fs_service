#include "applicationcontext.h"

#include "logging.h"
#include "unifiedinfostorage.h"
#include "settings.h"
// #include "sdreader.h"
#include "serialmanager.h"
#include "serialprotocoldispatcher.h"
#include "si3ktablehandler.h"
#include "protocol102.h"
#include "protocol212.h"
#include "protocolsi3k.h"

#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "databridge.h"
#include "exportersignalproxy.h"

#include "exportmanager.h"
#include "storageexportadapter.h"
#include "exporttable102.h"
#include "exporttable212.h"
#include "exporttablesi3k.h"
#include "pdfexporter102.h"
#include "pdfexporter212.h"
#include "pdfexportersi3k.h"

#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent, const QMap<QString, bool>& options)
    : QObject(parent)
{
    // Создание основных объектов (владеют this через parent)
    m_unifiedStorage = new UnifiedInfoStorage(this);
    // m_sdReader = new SDReader(m_unifiedStorage, this);

    // DataBridge и модели
    m_dataBridge = new DataBridge(this);
    m_tableIntervals = new TableModelIntervals(m_unifiedStorage, this);
    m_tableViolations = new TableModelViolations(m_tableIntervals, m_unifiedStorage, this);

    // Settings
    initSettings();
    parseOptions(options);

    // Экспортный модуль
    initExportManager();
    // Серийный менеджер (поток)
    initSerialManager();

    // Соединения
    initConnections();

    if (!m_nogui)
        initializeQmlTypes();
}

ApplicationContext::~ApplicationContext()
{
    // Остановка потока серийного порта
    if (m_serialThread && m_serialThread->isRunning()) {
        QMetaObject::invokeMethod(m_serialManager, [this]() {
            m_serialManager->closeSerialPort();
        }, Qt::BlockingQueuedConnection);
        m_serialThread->quit();
        m_serialThread->wait();
    }

    // Удаление объектов, живущих в другом потоке (не имеют parent)
    delete m_serialManager;
    delete m_si3kTableHandler;
    delete m_serialThread;
}

void ApplicationContext::initSettings() {
    m_settings = new Settings(this);
    // connect(m_settings, &Settings::daemonGenReportChanged,
    //         m_exportManager, [=](bool checked) {
    //     if(checked)
    //         m_exportManager->generatePdf();
    // });
    // connect(m_settings, &Settings::daemonGenTableChanged,
    //         m_exportManager, [=](bool checked) {
    //     if(checked)
    //         m_exportManager->generateTable();
    // });

}

void ApplicationContext::parseOptions(const QMap<QString, bool>& options)
{
    if(!m_settings)
        return;
    m_nogui = options.contains("daemonlaunch")
              && options.value("daemonlaunch")
              && (!m_settings->daemonLaunchGui());
}

void ApplicationContext::initSerialManager()
{
    m_serialThread = new QThread(this);

    // Менеджер создаём без parent – он будет перемещён в поток
    m_serialManager = new SerialManager(m_unifiedStorage);
    m_serialManager->moveToThread(m_serialThread);

    m_si3kTableHandler = new Si3kRangeTableHandler(m_serialManager);
    m_si3kTableHandler->moveToThread(m_serialThread);

    m_serialDispatcher = new SerialProtocolDispatcher(m_serialManager,
                                                      m_si3kTableHandler,
                                                      m_unifiedStorage,
                                                      this);
    m_serialThread->start();

    QMetaObject::invokeMethod(m_serialManager, &SerialManager::initComPort, Qt::QueuedConnection);

    registerProtocols();
    // download data immediately only when application is ran by daemon
    if(m_nogui) {
        if(m_settings->daemonGenReport()) {
            connect(m_serialManager, &SerialManager::logsReadFinished,
                    m_exportManager, &ExportManager::generatePdf);
        }
        if(m_settings->daemonGenTable()) {
            connect(m_serialManager, &SerialManager::logsReadFinished,
                    m_exportManager, &ExportManager::generateTable);
        }
        QMetaObject::invokeMethod(m_serialManager, &SerialManager::updateAllData, Qt::QueuedConnection);
    }
}

void ApplicationContext::registerProtocols()
{
    if (!m_serialDispatcher) return;

    m_serialDispatcher->registerProtocolFactory("102", [this]() {
        auto p = std::make_unique<Protocol102>();
        p->setParent(m_serialManager);
        return p;
    });
    m_serialDispatcher->registerProtocolFactory("si3k", [this]() {
        auto p = std::make_unique<ProtocolSi3k>();
        p->setParent(m_serialManager);
        return p;
    });
    m_serialDispatcher->registerProtocolFactory("212", [this]() {
        auto p = std::make_unique<Protocol212>();
        p->setParent(m_serialManager);
        return p;
    });
}

void ApplicationContext::parseArguments(const QMap<QString, QString>& args)
{
    if (args.contains("device") && !args.value("device").isEmpty()
        && args.contains("port") && !args.value("port").isEmpty()) {
        QString protocolName = args.value("device");
        QString port = args.value("port");
        emit daemonFoundDevice(protocolName, port);
    }
}

void ApplicationContext::initExportManager()
{
    // Адаптер поверх UnifiedInfoStorage – обеспечивает обратную совместимость
    m_exportDataProvider = new StorageExportAdapter(m_unifiedStorage, this);

    m_exportManager = new ExportManager(m_exportDataProvider, this);

    // Регистрируем таблицы
    m_exportManager->registerTable("102", new ExportTable102(m_exportDataProvider, m_exportManager));
    m_exportManager->registerTable("212", new ExportTable212(m_exportDataProvider, m_exportManager));
    m_exportManager->registerTable("si3k", new ExportTableSi3k(m_exportDataProvider, m_exportManager));

    // Регистрируем PDF
    m_exportManager->registerPdf("102", new PdfExporter102(m_exportDataProvider, m_exportManager));
    m_exportManager->registerPdf("212", new PdfExporter212(m_exportDataProvider, m_exportManager));
    m_exportManager->registerPdf("si3k", new PdfExporterSi3k(m_exportDataProvider, m_exportManager));

    // Прокси для QML
    m_exporterProxy = new ExporterSignalProxy(this);
    connect(m_exportManager, &ExportManager::activeTableChanged, this, [this]() {
        m_exporterProxy->connectTo(m_exportManager->activeTable());
    });
    connect(m_exportManager, &ExportManager::activePdfChanged, this, [this]() {
        m_exporterProxy->connectTo(m_exportManager->activePdf());
    });

}

void ApplicationContext::initConnections()
{
    // === Данные от устройства ===
    connect(m_serialDispatcher, &SerialProtocolDispatcher::controlRangeReadFinished,
            m_dataBridge, &DataBridge::onControlRangeReady, Qt::QueuedConnection);

    connect(m_serialDispatcher, &SerialProtocolDispatcher::logDataReady,
            m_unifiedStorage, &UnifiedInfoStorage::setLogData);

    connect(m_serialDispatcher, &SerialProtocolDispatcher::rangeTableReadFinished,
            m_tableIntervals, &TableModelIntervals::fillFromDeviceData);

    // === Хранилище -> UI ===
    connect(m_unifiedStorage, &UnifiedInfoStorage::logsDataChanged,
            m_dataBridge, &DataBridge::onLogDataReady);
    connect(m_unifiedStorage, &UnifiedInfoStorage::controlRangesChanged,
            m_dataBridge, &DataBridge::onControlRangeReady);
    connect(m_unifiedStorage, &UnifiedInfoStorage::inspectionDatesChanged,
            m_dataBridge, &DataBridge::onInspectionsReady);


    // === Смена активного протокола: обновляем и экспортёров ===
    connect(m_serialDispatcher, &SerialProtocolDispatcher::deviceFound,
            this, [this](const QString& type) {
                if (m_serialDispatcher->activeProtocol() != type)
                    m_serialDispatcher->setActiveProtocol(type);
                m_exportManager->setActiveTable(type);
                m_exportManager->setActivePdf(type);
            });

    connect(this, &ApplicationContext::daemonFoundDevice,
            m_serialDispatcher, &SerialProtocolDispatcher::setActiveProtocol);
    connect(this, &ApplicationContext::daemonFoundDevice,
            m_serialDispatcher, &SerialProtocolDispatcher::onDeviceFound);

    // === Пресеты и таблицы ===
    connect(m_unifiedStorage, &UnifiedInfoStorage::presetIndexChanged,
            m_tableIntervals, &TableModelIntervals::fillWithPresetValues);

    connect(m_si3kTableHandler, &Si3kRangeTableHandler::rangeTableReadFinished,
            m_unifiedStorage, &UnifiedInfoStorage::setTableIntervalsData, Qt::QueuedConnection);
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::violationCountersReadFinished,
            m_unifiedStorage, &UnifiedInfoStorage::setViolationsTable, Qt::QueuedConnection);

    connect(m_unifiedStorage, &UnifiedInfoStorage::violationsDataChanged,
            m_tableViolations, &TableModelViolations::fillFromModel, Qt::QueuedConnection);

    connect(m_tableIntervals, &TableModelIntervals::modelChanged,
            m_unifiedStorage, &UnifiedInfoStorage::setTableIntervalsData);
}

void ApplicationContext::registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context)
{
    m_engine = &engine;

    if (!m_nogui) {
        engine.rootContext()->setContextProperty("cppWebChannel", &m_webChannel);
        engine.rootContext()->setContextProperty("appContext", &context);
        engine.rootContext()->setContextProperty("tableIntervals", m_tableIntervals);
        engine.rootContext()->setContextProperty("tableViolations", m_tableViolations);
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule("fs_service.UI", "Main");
    }
}

void ApplicationContext::initializeQmlTypes()
{
    // Singletons
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "DeviceInfo", m_unifiedStorage);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialDispatcher", m_serialDispatcher);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "Si3kTableManager", m_si3kTableHandler);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "ExporterProxy", m_exporterProxy);
    // qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SDReader", m_sdReader);
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "Settings", m_settings);

    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "ExportManager", m_exportManager);

    qmlRegisterUncreatableMetaObject(
        Sensors::staticMetaObject,
        "fs_service.Sensors", 1, 0, "Sensors",
        "Cannot create Sensors namespace");
    qmlRegisterUncreatableMetaObject(
        Device::staticMetaObject,
        "fs_service.DeviceStates", 1, 0, "DeviceState",
        "Cannot create DeviceStates namespace");

    setupDataBridge();
}

void ApplicationContext::setupDataBridge()
{
    m_webChannel.registerObject("dataBridge", m_dataBridge);
}