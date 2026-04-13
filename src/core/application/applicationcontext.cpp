// applicationcontext.cpp
#include "applicationcontext.h"
#include "logging.h"
#include "applicationconfiguration.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "serialmanagerdispatcher.h"
#include "deviceinfodispatcher.h"
#include "exportersignalproxy.h"
#include "daemoncore.h"
#include "serialsignalproxy.h"
#include "unifiedinfostorage.h"
#include "logprocessor1xx.h"
#include "logprocessorsi3k.h"
#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent, bool daemonMode)
    : QObject(parent)
    , m_daemonMode(daemonMode)
{
    m_logger        = std::make_unique<Logger>();
    m_unifiedStorage = std::make_unique<UnifiedInfoStorage>();

    // Менеджер + поток — один раз
    m_serialManager = std::make_unique<SerialManager>(m_unifiedStorage.get());
    m_serialThread  = new QThread(this);
    m_serialManager->moveToThread(m_serialThread);
    m_serialThread->start();

    // Диспетчеры — после moveToThread, чтобы connect выбрал QueuedConnection
    m_serialDispatcher = std::make_unique<SerialManagerDispatcher>(
    m_serialManager.get(), m_unifiedStorage.get());
    // m_infoDispatcher   = std::make_unique<DeviceInfoDispatcher>(m_serialDispatcher.get());
    m_exportDispatcher = std::make_unique<ExportDispatcher>();

    // Прокси и бридж — до initConnections
    m_serialProxy    = std::make_unique<SerialSignalProxy>(this);
    m_exporterProxy  = std::make_unique<ExporterSignalProxy>();
    m_dataBridge     = std::make_unique<DataBridge>(this);

    // Экспортёры
    m_exportTable1xx  = std::make_unique<ExportTable1xx>();
    m_exportTable2xx  = std::make_unique<ExportTable2xx>();
    m_exportTableSi3k = std::make_unique<ExportTableSi3k>();

    registerProtocols();
    registerExporters();
    registerStorage();
    initConnections();

    if (!m_daemonMode)
        initializeQmlTypes();
    else
        m_daemon = std::make_unique<DaemonCore>(m_serialDispatcher.get(), this);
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
    // Регистрируем фабрики протоколов (а не сами протоколы!)
    // Это решает проблему с unique_ptr в QMap

    m_serialDispatcher->registerProtocolFactory("1xx", [this]() {
        return std::make_unique<Protocol1xx>(m_serialManager->serialPort());
    });

    m_serialDispatcher->registerProtocolFactory("si3k", [this]() {
        return std::make_unique<ProtocolSi3k>(m_serialManager->serialPort());
    });

    // Устанавливаем протокол по умолчанию
    m_serialDispatcher->setActiveProtocol("si3k");
}

void ApplicationContext::registerExporters()
{
    if (!m_exportDispatcher) return;

    m_exportDispatcher->registerExporter("si3k", m_exportTableSi3k.get());
    m_exportDispatcher->registerExporter("1xx", m_exportTable1xx.get());
    m_exportDispatcher->registerExporter("2xx", m_exportTable2xx.get());
}

void ApplicationContext::registerStorage() {
    if(!m_infoDispatcher) return;
    // m_infoDispatcher->registerStorage("1xx", m_)
}

void ApplicationContext::initConnections()
{
    // === Соединения для поиска устройств ===
    connect(m_serialDispatcher.get(), &SerialManagerDispatcher::deviceFound,
            m_serialProxy.get(), &SerialSignalProxy::onDeviceFoundProxy);
    connect(m_serialDispatcher.get(), &SerialManagerDispatcher::failedToConnect,
            m_serialProxy.get(), &SerialSignalProxy::failedToConnect);
    connect(m_serialDispatcher.get(), &SerialManagerDispatcher::connected,
            m_serialProxy.get(), &SerialSignalProxy::connected);

    // === Соединения для данных от устройства ===
    connect(m_serialDispatcher.get(), &SerialManagerDispatcher::controlRangeReadFinished,
            m_dataBridge.get(), &DataBridge::onControlRangeReady, Qt::QueuedConnection);
    // connect(m_serialDispatcher.get(), &SerialManagerDispatcher::serialNumberReadFinished,
    //         m_dataBridge.get(), &DataBridge::onSerialNumberReady, Qt::QueuedConnection);
    // connect(m_serialDispatcher.get(), &SerialManagerDispatcher::firmwareVersionReadFinished,
    //         m_dataBridge.get(), &DataBridge::onFirmwareVersionReady, Qt::QueuedConnection);

    // Логи идут в хранилище
    connect(m_serialDispatcher.get(), &SerialManagerDispatcher::logDataReady,
            m_unifiedStorage.get(), &UnifiedInfoStorage::setLogData);

    // === Соединения хранилища с UI ===
    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::logsDataChanged,
            m_dataBridge.get(), &DataBridge::onLogDataReady);
    connect(m_unifiedStorage.get(), &UnifiedInfoStorage::controlRangesChanged,
            m_dataBridge.get(), &DataBridge::onControlRangeReady);

    // === Смена активного протокола ===
    // applicationcontext.cpp - в initConnections() добавить
    connect(m_serialDispatcher.get(), &SerialManagerDispatcher::deviceFound,
            this, [this](const QString& protocolType) {
                // Убеждаемся, что активный протокол соответствует найденному устройству
                if (m_serialDispatcher->activeProtocol() != protocolType) {
                    m_serialDispatcher->setActiveProtocol(protocolType);
                }
                // m_infoDispatcher->setActiveStorage(protocolType);
                m_exportDispatcher->setActiveExporter(protocolType);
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
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialProxy", m_serialProxy.get());
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "TableExporterProxy", m_exporterProxy.get());
    qmlRegisterSingletonInstance("fs_service.Reports", 1, 0, "TableExportDispatcher", m_exportDispatcher.get());

    // Интерфейсы (не создаваемые)
    // qmlRegisterUncreatableType<AbstractInfoStorage>("fs_service.Storage", 1, 0, "AbstractInfoStorage", "Interface");
    qmlRegisterUncreatableType<AbstractSerialManager>("fs_service.Services", 1, 0, "AbstractSerialManager", "Interface");

    // Настройка DataBridge для WebChannel
    setupDataBridge();
}

void ApplicationContext::setupDataBridge()
{
    m_webChannel.registerObject("dataBridge", m_dataBridge.get());
}