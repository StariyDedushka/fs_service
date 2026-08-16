#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>
#include <QtWebChannel/QWebChannel>
#include <QThread>

// Владение объектами через parent-child: сырые указатели, памятью управляет Qt.
class Logger;
class UnifiedInfoStorage;
// class SDReader;
class Settings;
class SerialManager;
class SerialProtocolDispatcher;
class Si3kRangeTableHandler;
class TableModelIntervals;
class TableModelViolations;
class ExporterSignalProxy;
class ExportManager;
class IExportDataProvider;
#include "databridge.h"

class ApplicationContext : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(DataBridge* dataBridge READ getDataBridge CONSTANT FINAL)

public:
    explicit ApplicationContext(QObject *parent = nullptr, const QMap<QString, bool>& options = {});
    ~ApplicationContext();

    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);
    DataBridge *getDataBridge() const { return m_dataBridge; }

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


    // --- Основные сервисы (владеют ApplicationContext через parent-child) ---
    Logger *m_logger = nullptr;
    UnifiedInfoStorage *m_unifiedStorage = nullptr;
    Settings *m_settings = nullptr;
    // SDReader *m_sdReader = nullptr;

    // --- Серийный менеджер и поток ---
    QThread *m_serialThread = nullptr;
    SerialManager *m_serialManager = nullptr;               // живёт в m_serialThread
    Si3kRangeTableHandler *m_si3kTableHandler = nullptr;    // живёт в m_serialThread
    SerialProtocolDispatcher *m_serialDispatcher = nullptr; // главный поток

    // --- Экспорт ---
    IExportDataProvider *m_exportDataProvider = nullptr;    // StorageExportAdapter
    ExportManager *m_exportManager = nullptr;
    ExporterSignalProxy *m_exporterProxy = nullptr;

    // --- ViewModels и DataBridge ---
    DataBridge *m_dataBridge = nullptr;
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