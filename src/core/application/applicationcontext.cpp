// applicationcontext.cpp
#include "applicationcontext.h"
#include "logging.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "serialprotocoldispatcher.h"
#include "exportersignalproxy.h"
#include "daemoncore.h"
#include "protocol102.h"
#include "protocol212.h"
#include "protocolsi3k.h"

#include "unifiedinfostorage.h"
#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent, const QMap<QString, bool>& options)

    : QObject(parent)
{

    m_logger = std::make_unique<Logger>();
    m_unifiedStorage = std::make_unique<UnifiedInfoStorage>();
    m_sdReader = std::make_unique<SDReader>(m_unifiedStorage.get());
    m_exportDispatcher = std::make_unique<ExportDispatcher>();
    m_pdfExportDispatcher = std::make_unique<PdfExporterDispatcher>();
    m_exporterProxy = std::make_unique<ExporterSignalProxy>();
    m_dataBridge = std::make_unique<DataBridge>(this);
    m_exportTable102 = std::make_unique<ExportTable102>(m_unifiedStorage.get());
    m_exportTable212 = std::make_unique<ExportTable212>(m_unifiedStorage.get());
    m_exportTableSi3k = std::make_unique<ExportTableSi3k>(m_unifiedStorage.get());

    m_pdfExporterSi3k = std::make_unique<PdfExporterSi3k>(m_unifiedStorage.get());
    m_pdfExporter102 = std::make_unique<PdfExporter102>(m_unifiedStorage.get());
    m_pdfExporter212 = std::make_unique<PdfExporter212>(m_unifiedStorage.get());

    m_tableIntervals = std::make_unique<TableModelIntervals>(m_unifiedStorage.get(), this);
    m_tableViolations = std::make_unique<TableModelViolations>(m_tableIntervals.get(), m_unifiedStorage.get(), this);

    initSerialManager();  // ← async call
    initConnections();
    registerExporters();  // ← can be done immediately since exportDispatcher already exists

    parseOptions(options);
    // QML needs to be initialized only when the application is launched with GUI enabled
    if (!m_nogui)
        initializeQmlTypes();
    else
        m_daemon = std::make_unique<DaemonCore>(m_serialDispatcher.get(), this);

}

void ApplicationContext::parseArguments(const QMap<QString, QString>& args) {
    if(args.contains("device") && !args.value("device").isEmpty()
        && args.contains("port") && !args.value("port").isEmpty()) {
        QString protocolName = args.value("device");
        QString port = args.value("port");
        emit daemonFoundDevice(protocolName, port);
    }

}

void ApplicationContext::parseOptions(const QMap<QString, bool>& options) {

    if(options.contains("nogui"))
        m_nogui = options.value("nogui");
}

void ApplicationContext::initSerialManager()
{
    m_serialThread = new QThread(this);

    // Create manager
    auto* manager = new SerialManager(m_unifiedStorage.get());

    // Move to thread
    manager->moveToThread(m_serialThread);

    // Save pointer
    m_serialManager.reset(manager);

    // table handler for si3k specifically
    auto* si3kTableHandler = new Si3kRangeTableHandler(m_serialManager.get());
    si3kTableHandler->moveToThread(m_serialThread);
    m_si3kTableHandler.reset(si3kTableHandler);

    // Create dispatcher (in main thread)
    m_serialDispatcher = std::make_unique<SerialProtocolDispatcher>(
        m_serialManager.get(), m_si3kTableHandler.get(), m_unifiedStorage.get());


    // Start thread
    m_serialThread->start();

    // Initialize COM port in worker thread
    QMetaObject::invokeMethod(m_serialManager.get(), &SerialManager::initComPort, Qt::QueuedConnection);

    // Register protocols and connections
    registerProtocols();
}

ApplicationContext::~ApplicationContext()
{
    // Disconnect thread connections
    disconnect(m_serialThread, nullptr, nullptr, nullptr);

    // Close port in manager's thread
    if (m_serialThread->isRunning()) {
        QMetaObject::invokeMethod(m_serialManager.get(), [this]() {
            m_serialManager->closeSerialPort();
        }, Qt::BlockingQueuedConnection);
    }

    // Terminate thread
    m_serialThread->quit();
    m_serialThread->wait();

    delete m_engine;
}

void ApplicationContext::registerProtocols()
{
    if (!m_serialDispatcher) return;

    m_serialDispatcher->registerProtocolFactory("102", [this]() {
        auto protocol = std::make_unique<Protocol102>();
        protocol->setParent(m_serialManager.get());  // Important for correct parent
        return protocol;
    });

    m_serialDispatcher->registerProtocolFactory("si3k", [this]() {
        auto protocol = std::make_unique<ProtocolSi3k>();
        protocol->setParent(m_serialManager.get());
        return protocol;
    });

    m_serialDispatcher->registerProtocolFactory("212", [this]() {
        auto protocol = std::make_unique<Protocol212>();
        protocol->setParent(m_serialManager.get());
        return protocol;
    });

}

void ApplicationContext::registerExporters()
{
    if (!m_exportDispatcher || !m_pdfExportDispatcher) return;

    m_exportDispatcher->registerExporter("si3k", m_exportTableSi3k.get());
    m_exportDispatcher->registerExporter("102", m_exportTable102.get());
    m_exportDispatcher->registerExporter("212", m_exportTable212.get());

    m_pdfExportDispatcher->registerExporter("si3k", m_pdfExporterSi3k.get());
    m_pdfExportDispatcher->registerExporter("102", m_pdfExporter102.get());
    m_pdfExportDispatcher->registerExporter("212", m_pdfExporter212.get());
}


void ApplicationContext::initConnections()
{

    // === Connections for data from device ===
    connect(m_serialDispatcher.get(), &SerialProtocolDispatcher::controlRangeReadFinished,
            m_dataBridge.get(), &DataBridge::onControlRangeReady, Qt::QueuedConnection);

    // Logs go to storage
    connect(m_serialDispatcher.get(), &SerialProtocolDispatcher::logDataReady,
            m_unifiedStorage.get(), &UnifiedInfoStorage::setLogData);

    connect(m_serialDispatcher.get(), &SerialProtocolDispatcher::rangeTableReadFinished,
            m_tableIntervals.get(), &TableModelIntervals::fillFromDeviceData);

    // === Storage connections to UI ===
    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::logsDataChanged,
            m_dataBridge.get(), &DataBridge::onLogDataReady);
    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::controlRangesChanged,
            m_dataBridge.get(), &DataBridge::onControlRangeReady);

    // === Active protocol change ===
    connect(m_serialDispatcher.get(), &SerialProtocolDispatcher::deviceFound,
            this, [this](const QString& type) {
                // Ensure active protocol matches the found device
                if (m_serialDispatcher->activeProtocol() != type) {
                    m_serialDispatcher->setActiveProtocol(type);
                }
                m_exportDispatcher->setActiveExporter(type);
                m_pdfExportDispatcher->setActiveExporter(type);
            });
    // === interface through the dispatcher when daemon
    // passed a device argument ===
    connect(this, &ApplicationContext::daemonFoundDevice,
            m_serialDispatcher.get(), &SerialProtocolDispatcher::setActiveProtocol);
    connect(this, &ApplicationContext::daemonFoundDevice,
            m_serialDispatcher.get(), &SerialProtocolDispatcher::onDeviceFound);

    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::presetIndexChanged,
            m_tableIntervals.get(), &TableModelIntervals::fillWithPresetValues);

    connect(m_si3kTableHandler.get(), &Si3kRangeTableHandler::rangeTableReadFinished,
            m_unifiedStorage.get(), &UnifiedInfoStorage::setTableIntervalsData, Qt::QueuedConnection);
    connect(m_si3kTableHandler.get(), &Si3kRangeTableHandler::violationCountersReadFinished,
            m_unifiedStorage.get(), &UnifiedInfoStorage::setViolationsTable, Qt::QueuedConnection);

    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::violationsDataChanged,
            m_tableViolations.get(), &TableModelViolations::fillFromModel, Qt::QueuedConnection);

    connect(m_tableIntervals.get(), &TableModelIntervals::modelChanged,
            m_unifiedStorage.get(), &UnifiedInfoStorage::setTableIntervalsData);

}

void ApplicationContext::registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context)
{
    m_engine = &engine;

    if (!m_nogui) {
        engine.rootContext()->setContextProperty("cppWebChannel", &m_webChannel);
        engine.rootContext()->setContextProperty("appContext", &context);
        engine.rootContext()->setContextProperty("tableIntervals", m_tableIntervals.get());
        engine.rootContext()->setContextProperty("tableViolations", m_tableViolations.get());
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule("fs_service.UI", "Main");
    }
}

void ApplicationContext::initializeQmlTypes() {

    // Singletons for QML
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "DeviceInfo", m_unifiedStorage.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialDispatcher", m_serialDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "Si3kTableManager", m_si3kTableHandler.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "ExporterProxy", m_exporterProxy.get());
    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "TableExportDispatcher", m_exportDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "PdfExportDispatcher", m_pdfExportDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SDReader", m_sdReader.get());
    qmlRegisterUncreatableMetaObject(
        Sensors::staticMetaObject,   // namespace meta-object
        "fs_service.Sensors",        // URI to import in QML
        1, 0,                        // major and minor versions
        "Sensors",                   // name in QML (what is written before the dot)
        "Cannot create Sensors namespace"
        );
    qmlRegisterUncreatableMetaObject(
        Device::staticMetaObject,   // namespace meta-object
        "fs_service.DeviceStates",        // URI to import in QML
        1, 0,                        // major and minor versions
        "DeviceState",                   // name in QML (what is written before the dot)
        "Cannot create DeviceStates namespace"
        );

    // Interfaces (non-creatable)

    // Setup DataBridge for WebChannel
    setupDataBridge();
}

void ApplicationContext::setupDataBridge()
{
    m_webChannel.registerObject("dataBridge", m_dataBridge.get());
}