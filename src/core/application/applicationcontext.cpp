// applicationcontext.cpp
#include "applicationcontext.h"
#include "logging.h"
// #include "applicationconfiguration.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "serialprotocoldispatcher.h"
#include "exportersignalproxy.h"
#include "daemoncore.h"

#include "unifiedinfostorage.h"
#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent, bool daemonMode)
    : QObject(parent)
    , m_daemonMode(daemonMode)
{
    m_logger = std::make_unique<Logger>();
    m_unifiedStorage = std::make_unique<UnifiedInfoStorage>();
    m_exportDispatcher = std::make_unique<ExportDispatcher>();
    m_pdfExportDispatcher = std::make_unique<PdfExporterDispatcher>();
    m_exporterProxy = std::make_unique<ExporterSignalProxy>();
    m_dataBridge = std::make_unique<DataBridge>(this);
    m_exportTable1xx = std::make_unique<ExportTable1xx>(m_unifiedStorage.get());
    m_exportTable2xx = std::make_unique<ExportTable2xx>(m_unifiedStorage.get());
    m_exportTableSi3k = std::make_unique<ExportTableSi3k>(m_unifiedStorage.get());

    m_pdfExporterSi3k = std::make_unique<PdfExporterSi3k>(m_unifiedStorage.get());
    m_pdfExporter1xx = std::make_unique<PdfExporter1xx>(m_unifiedStorage.get());
    m_pdfExporter2xx = std::make_unique<PdfExporter2xx>(m_unifiedStorage.get());

    initSerialManager();  // ← асинхронный вызов
    registerExporters();  // ← это можно делать сразу, т.к. exportDispatcher уже есть
    // registerProtocols() и initConnections() теперь внутри initSerialManager() после создания диспетчера

    if (!m_daemonMode)
        initializeQmlTypes();
    else
        m_daemon = std::make_unique<DaemonCore>(m_serialDispatcher.get(), this);
}

void ApplicationContext::initSerialManager()
{
    m_serialThread = new QThread(this);

    // Создаём менеджер
    auto* manager = new SerialManager(m_unifiedStorage.get());

    // Перемещаем в поток
    manager->moveToThread(m_serialThread);

    // Сохраняем указатель
    m_serialManager.reset(manager);

    // Создаём диспетчер (в главном потоке)
    m_serialDispatcher = std::make_unique<SerialProtocolDispatcher>(
        m_serialManager.get(), m_unifiedStorage.get());

    // Запускаем поток
    m_serialThread->start();

    // Инициализируем COM-порт в рабочем потоке
    QMetaObject::invokeMethod(m_serialManager.get(), &SerialManager::initComPort, Qt::QueuedConnection);

    // Регистрируем протоколы и соединения
    registerProtocols();
    initConnections();
}

ApplicationContext::~ApplicationContext()
{
    // Отключаем соединения с потоком
    disconnect(m_serialThread, nullptr, nullptr, nullptr);

    // Закрываем порт в потоке менеджера
    if (m_serialThread->isRunning()) {
        QMetaObject::invokeMethod(m_serialManager.get(), [this]() {
            m_serialManager->closeSerialPort();
        }, Qt::BlockingQueuedConnection);
    }

    // Завершаем поток
    m_serialThread->quit();
    m_serialThread->wait();

    delete m_engine;
}

void ApplicationContext::registerProtocols()
{
    if (!m_serialDispatcher) return;

    m_serialDispatcher->registerProtocolFactory("1xx", [this]() {
        auto protocol = std::make_unique<Protocol1xx>();
        protocol->setParent(m_serialManager.get());  // Важно для правильного parent
        return protocol;
    });

    m_serialDispatcher->registerProtocolFactory("si3k", [this]() {
        auto protocol = std::make_unique<ProtocolSi3k>();
        protocol->setParent(m_serialManager.get());
        return protocol;
    });

    m_serialDispatcher->registerProtocolFactory("2xx", [this]() {
        auto protocol = std::make_unique<Protocol2xx>();
        protocol->setParent(m_serialManager.get());
        return protocol;
    });

    m_serialDispatcher->setActiveProtocol("si3k");
}

void ApplicationContext::registerExporters()
{
    if (!m_exportDispatcher || !m_pdfExportDispatcher) return;

    m_exportDispatcher->registerExporter("si3k", m_exportTableSi3k.get());
    m_exportDispatcher->registerExporter("1xx", m_exportTable1xx.get());
    m_exportDispatcher->registerExporter("2xx", m_exportTable2xx.get());

    m_pdfExportDispatcher->registerExporter("si3k", m_pdfExporterSi3k.get());
    m_pdfExportDispatcher->registerExporter("1xx", m_pdfExporter1xx.get());
    m_pdfExportDispatcher->registerExporter("2xx", m_pdfExporter2xx.get());
}

void ApplicationContext::registerStorage() {
    // if(!m_infoDispatcher) return;
    // m_infoDispatcher->registerStorage("1xx", m_)
}

void ApplicationContext::initConnections()
{

    // === Соединения для данных от устройства ===
    connect(m_serialDispatcher.get(), &SerialProtocolDispatcher::controlRangeReadFinished,
            m_dataBridge.get(), &DataBridge::onControlRangeReady, Qt::QueuedConnection);

    // Логи идут в хранилище
    connect(m_serialDispatcher.get(), &SerialProtocolDispatcher::logDataReady,
            m_unifiedStorage.get(), &UnifiedInfoStorage::setLogData);

    // === Соединения хранилища с UI ===
    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::logsDataChanged,
            m_dataBridge.get(), &DataBridge::onLogDataReady);
    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::controlRangesChanged,
            m_dataBridge.get(), &DataBridge::onControlRangeReady);

    // === Смена активного протокола ===
    // applicationcontext.cpp - в initConnections() добавить
    connect(m_serialDispatcher.get(), &SerialProtocolDispatcher::deviceFound,
            this, [this](const QString& type) {
                // Убеждаемся, что активный протокол соответствует найденному устройству
                if (m_serialDispatcher->activeProtocol() != type) {
                    m_serialDispatcher->setActiveProtocol(type);
                }
                m_exportDispatcher->setActiveExporter(type);
                m_pdfExportDispatcher->setActiveExporter(type);
            });

}

void ApplicationContext::registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context)
{
    m_engine = &engine;

    if (!m_daemonMode) {
        engine.rootContext()->setContextProperty("cppWebChannel", &m_webChannel);
        engine.rootContext()->setContextProperty("appContext", &context);
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule("fs_service.UI", "Main");
    }
}

void ApplicationContext::initializeQmlTypes()
{
    // Регистрация типов для QML
    qmlRegisterType<TableModelIntervals>("fs_service.ViewModels", 1, 0, "TableModelIntervals");
    qmlRegisterType<TableModelViolations>("fs_service.ViewModels", 1, 0, "TableModelViolations");

    // Синглтоны для QML
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "DeviceInfo", m_unifiedStorage.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialDispatcher", m_serialDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "ExporterProxy", m_exporterProxy.get());
    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "TableExportDispatcher", m_exportDispatcher.get());
    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "PdfExportDispatcher", m_pdfExportDispatcher.get());
    qmlRegisterUncreatableMetaObject(
        Sensors::staticMetaObject,   // мета-объект namespace
        "fs_service.Sensors",        // URI, по которому импортируем в QML
        1, 0,                        // мажорная и минорная версии
        "Sensors",                   // имя в QML (то, что пишем перед точкой)
        "Cannot create Sensors namespace"
        );

    // Интерфейсы (не создаваемые)

    // Настройка DataBridge для WebChannel
    setupDataBridge();
}

void ApplicationContext::setupDataBridge()
{
    m_webChannel.registerObject("dataBridge", m_dataBridge.get());
}