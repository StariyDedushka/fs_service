#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>
#include <QtWebChannel/QWebChannel>
#include <QThread>

// Владение объектами через parent-child: сырые указатели, памятью управляет Qt.
class Logger;
class Settings;
class AutostartManager;
class SerialManager;
class SerialProtocolDispatcher;
class DeviceStatus;
class Si3kRangeTableHandler;
class Si3kTableGateway;
class TableModelIntervals;
class TableModelViolations;
class ExporterSignalProxy;
class ExportManager;
class IExportDataProvider;
class LogRepository;
class ReportMetadata;
class SDManager;
#include "databridge.h"
#include "chartexportbridge.h"

class ApplicationContext : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(DataBridge* dataBridge READ getDataBridge CONSTANT FINAL)
    Q_PROPERTY(ChartExportBridge* chartExportBridge READ getChartExportBridge CONSTANT FINAL)
    // Read from QApplication rather than the APP_VERSION macro directly -- keeps a
    // single source of truth (CMakeLists.txt's PROJECT_VERSION -> version.h ->
    // QApplication::setApplicationVersion() in main.cpp) instead of a second parallel
    // definition. See docs/claude/versioning.md.
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT FINAL)

public:
    explicit ApplicationContext(QObject *parent = nullptr, const QMap<QString, bool>& options = {});
    ~ApplicationContext();

    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);
    DataBridge *getDataBridge() const { return m_dataBridge; }
    ChartExportBridge *getChartExportBridge() const { return m_chartExportBridge; }
    QString appVersion() const { return QCoreApplication::applicationVersion(); }

    void initializeQmlTypes();
    void setupDataBridge();
    void parseArguments(const QMap<QString, QString>& args);

signals:
    void daemonFoundDevice(const QString& device, const QString& port);

private:
    void initConnections();
    void registerProtocols();
    void initSerialManager();
    void initExportManager();
    void initSettings();
    void parseOptions(const QMap<QString, bool>& options);
    // Wires the daemon-triggered auto report/table generation (Settings::daemonGenReport
    // /daemonGenTable). Split out of initSerialManager() because it needs m_exportManager,
    // which — now that ExportDataAggregator depends on m_serialDispatcher — must be
    // constructed *after* initSerialManager() runs, reversing the two functions' old
    // relative order. See refactoring-plan.md.
    void initDaemonAutoDownload();


    // --- Основные сервисы (владеют ApplicationContext через parent-child) ---
    Logger *m_logger = nullptr;
    Settings *m_settings = nullptr;
    AutostartManager *m_autostartManager = nullptr;
    LogRepository *m_logRepository = nullptr;
    ReportMetadata *m_reportMetadata = nullptr;

    // --- Серийный менеджер и поток ---
    QThread *m_serialThread = nullptr;
    SerialManager *m_serialManager = nullptr;               // живёт в m_serialThread
    Si3kRangeTableHandler *m_si3kTableHandler = nullptr;    // живёт в m_serialThread
    SerialProtocolDispatcher *m_serialDispatcher = nullptr; // главный поток
    DeviceStatus *m_deviceStatus = nullptr;                 // главный поток
    Si3kTableGateway *m_si3kTableGateway = nullptr;         // главный поток
    SDManager *m_sdManager = nullptr;                       // главный поток, own worker thread internally

    // --- Экспорт ---
    IExportDataProvider *m_exportDataProvider = nullptr;    // ExportDataAggregator
    ExportManager *m_exportManager = nullptr;
    ExporterSignalProxy *m_exporterProxy = nullptr;

    // --- ViewModels и DataBridge ---
    DataBridge *m_dataBridge = nullptr;
    ChartExportBridge *m_chartExportBridge = nullptr;   // главный поток, drives ChartExportView.qml
    TableModelIntervals *m_tableIntervals = nullptr;
    TableModelViolations *m_tableViolations = nullptr;

    // --- WebChannel и QML ---
    QWebChannel m_webChannel;
    QQmlApplicationEngine *m_engine = nullptr;

    bool m_nogui = false;
    bool m_daemonGenReport = false;
    bool m_daemonGenTable = false;
};

#endif // APPLICATIONCONTEXT_H
