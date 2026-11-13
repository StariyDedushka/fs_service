#include "applicationcontext.h"

#include "logging.h"
#include "settings.h"
#include "autostartmanager.h"
#include "serialmanager.h"
#include "serialprotocoldispatcher.h"
#include "devicestatus.h"
#include "si3ktablehandler.h"
#include "si3ktablegateway.h"
#include "sdmanager.h"
#include "protocol102.h"
#include "protocol212.h"
#include "protocolsi3k.h"

#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "databridge.h"
#include "exportersignalproxy.h"

#include "exportmanager.h"
#include "exportdataaggregator.h"
#include "logrepository.h"
#include "reportmetadata.h"
#include "exporttable102.h"
#include "exporttable212.h"
#include "exporttablesi3k.h"
#include "pdfexporter102.h"
#include "pdfexporter212.h"
#include "pdfexportersi3k.h"
#include "chartexportbridge.h"

#include <QtWebChannel/QWebChannel>

ApplicationContext::ApplicationContext(QObject *parent, const QMap<QString, bool>& options)
    : QObject(parent)
{
    // DataBridge и модели
    m_dataBridge = new DataBridge(this);
    m_chartExportBridge = new ChartExportBridge(this);
    m_logRepository = new LogRepository(this);
    m_reportMetadata = new ReportMetadata(this);
    m_tableIntervals = new TableModelIntervals(this);
    m_tableViolations = new TableModelViolations(m_tableIntervals, this);
    // Independent of the serial thread/dispatcher entirely — SD reading is optional,
    // self-contained (owns its own worker thread internally), and only feeds the same
    // LogRepository the serial path already feeds. See initConnections().
    m_sdManager = new SDManager(this);

    // Settings
    initSettings();
    parseOptions(options);

    // Серийный менеджер (поток) — must run before initExportManager(), since
    // ExportDataAggregator now depends on m_serialDispatcher (reversed from the old
    // order, where export init ran first and serial init depended on m_exportManager —
    // that dependency moved to initDaemonAutoDownload(), which now runs after both).
    initSerialManager();
    // Экспортный модуль
    initExportManager();

    // Соединения
    initConnections();
    initDaemonAutoDownload();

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
    // Reconciles the real OS-level autostart entry against the persisted preference
    // on every construction (see AutostartManager's own constructor) -- constructed
    // unconditionally here, same as m_settings, but only exposed to QML in
    // initializeQmlTypes() (gated on !m_nogui like everything else there).
    m_autostartManager = new AutostartManager(this);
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
    m_serialManager = new SerialManager();
    m_serialManager->moveToThread(m_serialThread);

    m_si3kTableHandler = new Si3kRangeTableHandler(m_serialManager);
    m_si3kTableHandler->moveToThread(m_serialThread);

    m_serialDispatcher = new SerialProtocolDispatcher(m_serialManager, this);
    m_deviceStatus = new DeviceStatus(m_serialManager, m_serialDispatcher, this);
    m_si3kTableGateway = new Si3kTableGateway(m_si3kTableHandler, this);
    m_serialThread->start();

    QMetaObject::invokeMethod(m_serialManager, &SerialManager::initComPort, Qt::QueuedConnection);

    registerProtocols();
}

void ApplicationContext::initDaemonAutoDownload()
{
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
    // Composes DeviceStatus/LogRepository/ReportMetadata into IExportDataProvider —
    // replaced the old adapter over UnifiedInfoStorage. The critical-violation check
    // is injected as a plain callable (not a TableModelViolations* — `reports`
    // doesn't depend on `core`, see ExportDataAggregator's own doc comment); safe to
    // capture `this` here even though m_tableViolations is only actually
    // dereferenced later, at report-generation time, well after construction.
    m_exportDataProvider = new ExportDataAggregator(
        m_deviceStatus, m_logRepository, m_reportMetadata,
        [this]() { return m_tableViolations->hasCriticalViolation(); },
        [this]() { return m_tableViolations->hasViolationData(); }, this);

    m_exportManager = new ExportManager(m_exportDataProvider, this);
    m_exportManager->setChartExportBridge(m_chartExportBridge);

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

    // Report output folder: chosen by the user (first-run prompt in Main.qml,
    // changeable from the report settings), persisted in config.ini -- see complaint
    // R0 about reports silently landing next to the installed program on C:.
    m_exportManager->setReportDirectory(m_settings->reportDirectory());
    connect(m_settings, &ISettings::settingChanged, this, [this](const QString &key, const QVariant &) {
        if (key == QLatin1String("report/directory"))
            m_exportManager->setReportDirectory(m_settings->reportDirectory());
    });

}

void ApplicationContext::initConnections()
{
    // Old session's log data must not still look current after a disconnect — same
    // signals DeviceStatus::resetDeviceStatus() already listens to. See
    // docs/claude/device-session.md.
    connect(m_serialDispatcher, &SerialProtocolDispatcher::disconnected,
            m_logRepository, &LogRepository::clear);
    connect(m_serialDispatcher, &SerialProtocolDispatcher::failedToConnect,
            m_logRepository, &LogRepository::clear);

    // === Данные от устройства === (connected directly to the real worker-thread
    // sources — SerialProtocolDispatcher no longer proxies these; see its class doc)
    connect(m_serialManager, &SerialManager::controlRangeReadFinished,
            m_dataBridge, &DataBridge::onControlRangeReady, Qt::QueuedConnection);
    // Deliberately not also connected to DeviceStatus::controlRangesChanged (which
    // fires from the DevicePage sliders/combo while the user is still editing,
    // before anything is written to the device) -- the chart's control-range band
    // must only ever reflect what the device actually reports, not an in-progress,
    // unsaved local edit. That second connection used to exist here and made the
    // chart's band jump around live as the sliders were dragged on a completely
    // different page.

    // logDataReady doesn't carry the control-range values scoreRecords() needs — those
    // live on DeviceStatus, so a small lambda reads them synchronously here. Safe: this
    // lambda itself is the queued-connection target, so by the time it runs we're
    // already on the main thread — an ordinary same-thread read, not a cross-thread one.
    connect(m_serialManager, &SerialManager::logDataReady,
            this, [this](const QVector<Data::LogPoint> &data) {
        m_logRepository->setLogData(data,
            m_deviceStatus->getControlRangeLower(Sensors::TemperatureIn),
            m_deviceStatus->getControlRangeUpper(Sensors::TemperatureIn),
            m_deviceStatus->getControlRangeLower(Sensors::HumidityIn),
            m_deviceStatus->getControlRangeUpper(Sensors::HumidityIn));
    }, Qt::QueuedConnection);

    connect(m_si3kTableHandler, &Si3kRangeTableHandler::rangeTableReadFinished,
            m_tableIntervals, &TableModelIntervals::fillFromDeviceData, Qt::QueuedConnection);

    // === SD card import: same LogRepository, same existing pipeline, different source.
    // SDManager already emits an already-parsed ProcessedLogBatch on the main thread,
    // and now also carries the device identity read from the block header (model,
    // serial, factory calibration date) plus any control ranges found in the block.
    // Order matters: identity and ranges must be in DeviceStatus BEFORE setLogData(),
    // because LogRepository scores points against the control ranges it is given. ===
    connect(m_sdManager, &SDManager::logDataReady,
            this, [this](const ProcessedLogBatch &data) {
        const QString type = m_sdManager->lastModelType();
        const QString sdSerial = m_sdManager->selectedDeviceSerial();
        // An SD report describes the CARD, not whatever device happens to be plugged
        // in: take model/serial from the block header even if a live device is
        // connected. For the date, prefer the live device only when it is the SAME
        // unit AND its verification date is actually set; otherwise use the card's
        // factory date (the device in the customer's session had flag=0, and the
        // report used a manually typed date instead of the card's).
        const QString liveSerial = m_deviceStatus->sn();
        const bool sameDevice = liveSerial.isEmpty() || liveSerial == sdSerial;
        const bool liveDateValid = sameDevice && m_deviceStatus->verificationDate().isValid();
        constexpr bool forceSdIdentity = true;
        m_deviceStatus->setIdentityFromSdRead(type, sdSerial, QDate(), forceSdIdentity);

        // The card may hold 102 and 212 blocks; switching devices must not leave the
        // previous device's ranges behind (they would be scored as violations).
        for (Sensors::ReadingType sensor : {Sensors::TemperatureIn, Sensors::TemperatureOut,
                                           Sensors::HumidityIn, Sensors::HumidityOut}) {
            m_deviceStatus->setControlRange(sensor, 0, 0);
        }
        for (Sensors::ReadingType sensor : {Sensors::TemperatureIn, Sensors::TemperatureOut,
                                           Sensors::HumidityIn, Sensors::HumidityOut}) {
            if (m_sdManager->hasControlRange(sensor)) {
                m_deviceStatus->setControlRange(sensor,
                                                m_sdManager->controlRangeLower(sensor),
                                                m_sdManager->controlRangeUpper(sensor));
            }
        }

        // Reports print "Следующая поверка" = factory date + 2 years (same rule as the
        // reference tool); SDManager derives it from the block header's THDate.
        const QDate nextCalibration = QDate::fromString(
            m_sdManager->selectedDeviceNextCalibrationDate(), "dd.MM.yyyy");
        if (nextCalibration.isValid() && !liveDateValid)
            m_deviceStatus->setIdentityFromSdRead(type, sdSerial,
                                                  nextCalibration.addYears(-2),
                                                  forceSdIdentity);

        m_exportManager->setActiveTable(type);
        m_exportManager->setActivePdf(type);

        m_logRepository->setLogData(data,
            m_deviceStatus->getControlRangeLower(Sensors::TemperatureIn),
            m_deviceStatus->getControlRangeUpper(Sensors::TemperatureIn),
            m_deviceStatus->getControlRangeLower(Sensors::HumidityIn),
            m_deviceStatus->getControlRangeUpper(Sensors::HumidityIn));
    });

    connect(m_serialManager, &SerialManager::inspectionDatesReadFinished,
            m_logRepository, &LogRepository::setInspectionDates, Qt::QueuedConnection);
    connect(m_serialManager, &SerialManager::inspectionDatesReadFinished,
            m_dataBridge, &DataBridge::onInspectionsReady, Qt::QueuedConnection);

    // LogRepository needs the current measure interval for its violation/norm-time
    // calculations (see logrepository.h). Connected straight to SerialManager's
    // payload-carrying signal rather than reading DeviceStatus's cache off the back of
    // its own proxied intervalReadFinished() — DeviceStatus listens to the same
    // SerialManager signal independently, and going through it here would race against
    // that independent, separately-queued update (whichever queued handler happens to
    // run first).
    connect(m_serialManager, &SerialManager::intervalReadFinished,
            m_logRepository, &LogRepository::setMeasureInterval, Qt::QueuedConnection);

    // === Логи -> UI (LogRepository пересобирает "cut"/filtered данные сам и уведомляет) ===
    connect(m_logRepository, &LogRepository::logsDataChanged,
            m_dataBridge, &DataBridge::onLogDataReady);

    connect(this, &ApplicationContext::daemonFoundDevice,
            m_serialDispatcher, &SerialProtocolDispatcher::setActiveProtocol);
    connect(this, &ApplicationContext::daemonFoundDevice,
            m_serialDispatcher, &SerialProtocolDispatcher::onDeviceFound);

    // === Смена активного протокола: обновляем и экспортёров ===
    connect(m_serialDispatcher, &SerialProtocolDispatcher::deviceFound,
            this, [this](const QString& type) {
                if (m_serialDispatcher->activeProtocol() != type)
                    m_serialDispatcher->setActiveProtocol(type);
                m_exportManager->setActiveTable(type);
                m_exportManager->setActivePdf(type);
            });

    // === Таблицы (si3k) — подключены напрямую к моделям, без промежуточного storage ===
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::rangeTableReadStarted,
            m_si3kTableGateway, &Si3kTableGateway::rangeTableReadStarted, Qt::QueuedConnection);
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::rangeTableReadFinished,
            m_si3kTableGateway, [gateway = m_si3kTableGateway](const QVector<TableIntervals::RangeTableEntry> &table) {
                emit gateway->rangeTableReadFinished(table.size());
            }, Qt::QueuedConnection);
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::rangeTableReadFailed,
            m_si3kTableGateway, &Si3kTableGateway::rangeTableReadFailed, Qt::QueuedConnection);
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::violationCountersReadFinished,
            m_tableViolations, &TableModelViolations::fillFromModel, Qt::QueuedConnection);
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::violationCountersReadFailed,
            m_si3kTableGateway, &Si3kTableGateway::violationCountersReadFailed, Qt::QueuedConnection);
    // Different signature (QVector<...> vs int) than the sibling forward above, so
    // this can't be a plain signal-to-signal connect -- reduced to just the count,
    // which is all QML actually needs (see the signal's own doc comment).
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::violationCountersReadFinished,
            m_si3kTableGateway, [gateway = m_si3kTableGateway](const QVector<TableViolations::ViolationCounters> &counters) {
                emit gateway->violationCountersReadFinished(counters.size());
            }, Qt::QueuedConnection);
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
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "LogRepository", m_logRepository);
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "ReportMetadata", m_reportMetadata);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialDispatcher", m_serialDispatcher);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "DeviceStatus", m_deviceStatus);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "Si3kTableGateway", m_si3kTableGateway);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SDManager", m_sdManager);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "ExporterProxy", m_exporterProxy);
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "Settings", m_settings);
    qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "Autostart", m_autostartManager);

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
