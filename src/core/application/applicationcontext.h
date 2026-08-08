// applicationcontext.h
#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>
#include <QtWebChannel/QWebChannel>
#include <memory>
#include <QThread>

#include "serialmanager.h"
#include "exportdispatcher.h"
#include "unifiedinfostorage.h"
#include "databridge.h"
#include "exporttable102.h"
#include "exporttable212.h"
#include "exporttablesi3k.h"
#include "pdfexportersi3k.h"
#include "pdfexporter102.h"
#include "pdfexporter212.h"
#include "pdfexporterdispatcher.h"
#include "sdreader.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "si3ktablehandler.h"

class Logger;
class TableModelIntervals;
class SerialProtocolDispatcher;
class DataBridge;
class DaemonCore;
class ExporterSignalProxy;
class Protocol102;
class Protocol212;
class ProtocolSi3k;


class ApplicationContext : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(DataBridge* dataBridge READ getDataBridge CONSTANT FINAL)

public:
    /**
     * @brief constructs most major objects of the application and manages their memory
     * @param this object's Qt parent used for automatic memory management
     * @param this parameter determines whether the application is launched in daemon mode (no UI)
     */
    ApplicationContext(QObject *parent = nullptr, const QMap<QString, bool>& options = {});
    ~ApplicationContext();

    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);
    DataBridge *getDataBridge() const { return m_dataBridge.get(); }

    /**
     * @brief Initializes QML data types such as singleton service objects for use in QML
     * @see qmlRegisterType
     * @see qmlRegisterSingletonInstance
     * @see setupDataBridge()
     */
    void initializeQmlTypes();
    /**
     * @brief registers the data bridge in the web channel used in charts
     * @details Charts.js that is used in the application for chart rendering is communicated with through a c++-js data bridge.
     * That bridge needs to be registered in a WebChannel object to be used by the browser emulator
     */
    void setupDataBridge();
    void parseArguments(const QMap<QString, QString>& args);

signals:
    void daemonFoundDevice(const QString& device, const QString& port);

private:
    /**
     * @brief sets up all Qt connections between the application's classes
     */
    void initConnections();
    /**
     * @brief registers microcontroller protocols in the protocol dispatcher object for further dispatching
     */
    void registerProtocols();
    /**
     * @brief registers exporter objects in the PDF/XLSX exporter dispatcher for further dispatching
     * @pre m_serialDispatcher и m_serialManager are initialized in the constructor
     * @see SerialProtocolDispatcher::registerProtocolFactory()
     * @see SerialProtocolDispatcher::setActiveProtocol()
     * @see Protocol212, ProtocolSi3k, Protocol102
     */
    void registerExporters();
    /**
     * @brief sets up the serial manager class in a separate thread
     * @details the function is one of the first called initializers that calls protocol intiialization (for own use)
     * and Qt connection init procedure
     * @see registerProtocols()
     * @see initConnections()
     */
    void initSerialManager();

    void parseOptions(const QMap<QString, bool>& options);

    std::unique_ptr<UnifiedInfoStorage> m_unifiedStorage;
    std::unique_ptr<SDReader> m_sdReader;

    // Диспетчеры
    std::unique_ptr<SerialProtocolDispatcher> m_serialDispatcher;
    std::unique_ptr<ExportDispatcher> m_exportDispatcher;
    std::unique_ptr<PdfExporterDispatcher> m_pdfExportDispatcher;
    std::unique_ptr<Si3kRangeTableHandler> m_si3kTableHandler;

    // Экспортёры
    std::unique_ptr<ExportTable102> m_exportTable102;
    std::unique_ptr<ExportTable212> m_exportTable212;
    std::unique_ptr<ExportTableSi3k> m_exportTableSi3k;

    std::unique_ptr<PdfExporterSi3k> m_pdfExporterSi3k;
    std::unique_ptr<PdfExporter102> m_pdfExporter102;
    std::unique_ptr<PdfExporter212> m_pdfExporter212;

    std::unique_ptr<SerialManager> m_serialManager;

    // Прокси для QML
    std::unique_ptr<ExporterSignalProxy> m_exporterProxy;
    std::unique_ptr<DataBridge> m_dataBridge;

    // Таблицы
    std::unique_ptr<TableModelIntervals> m_tableIntervals;
    std::unique_ptr<TableModelViolations> m_tableViolations;

    // Конфигурация и вспомогательные компоненты
    std::unique_ptr<Logger> m_logger;
    std::unique_ptr<DaemonCore> m_daemon;

    // WebChannel для JavaScript
    QWebChannel m_webChannel;
    QQmlApplicationEngine *m_engine = nullptr;

    // Поток для последовательных операций
    QThread *m_serialThread = nullptr;

    bool m_nogui = false;
};

#endif // APPLICATIONCONTEXT_H