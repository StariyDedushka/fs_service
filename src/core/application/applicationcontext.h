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
#include "protocol1xx.h"
#include "protocolsi3k.h"
#include "protocol2xx.h"
#include "abstractexporttable.h"
#include "exportdispatcher.h"
#include "unifiedinfostorage.h"
#include "databridge.h"
#include "exporttable1xx.h"
#include "exporttable2xx.h"
#include "exporttablesi3k.h"
#include "pdfexportersi3k.h"
#include "pdfexporter1xx.h"
#include "pdfexporter2xx.h"
#include "pdfexporterdispatcher.h"

class Logger;
class TableModelIntervals;
class SerialProtocolDispatcher;
class DataBridge;
class DaemonCore;
class ExporterSignalProxy;

class ApplicationContext : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(DataBridge* dataBridge READ getDataBridge CONSTANT FINAL)

public:
    ApplicationContext(QObject *parent = nullptr, bool daemonMode = false);
    ~ApplicationContext();

    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);
    DataBridge *getDataBridge() const { return m_dataBridge.get(); }

    void initializeQmlTypes();
    void setupDataBridge();

private:
    void initConnections();
    void registerProtocols();
    void registerExporters();
    void registerStorage();
    void initSerialManager();

    // Единое хранилище (теперь одно вместо двух)
    std::unique_ptr<UnifiedInfoStorage> m_unifiedStorage;

    // Диспетчеры
    std::unique_ptr<SerialProtocolDispatcher> m_serialDispatcher;
    std::unique_ptr<ExportDispatcher> m_exportDispatcher;
    std::unique_ptr<PdfExporterDispatcher> m_pdfExportDispatcher;

    // Экспортёры (остаются специфичными для типов устройств)
    std::unique_ptr<ExportTable1xx> m_exportTable1xx;
    std::unique_ptr<ExportTable2xx> m_exportTable2xx;
    std::unique_ptr<ExportTableSi3k> m_exportTableSi3k;

    std::unique_ptr<PdfExporterSi3k> m_pdfExporterSi3k;
    std::unique_ptr<PdfExporter1xx> m_pdfExporter1xx;
    std::unique_ptr<PdfExporter2xx> m_pdfExporter2xx;

    // Единый менеджер (один вместо двух)
    std::unique_ptr<SerialManager> m_serialManager;

    // Прокси для QML
    std::unique_ptr<ExporterSignalProxy> m_exporterProxy;
    std::unique_ptr<DataBridge> m_dataBridge;

    // Конфигурация и вспомогательные компоненты
    // std::unique_ptr<ApplicationConfiguration> m_config;
    std::unique_ptr<Logger> m_logger;
    std::unique_ptr<DaemonCore> m_daemon;

    // WebChannel для JavaScript
    QWebChannel m_webChannel;
    QQmlApplicationEngine *m_engine = nullptr;

    // Поток для последовательных операций
    QThread *m_serialThread = nullptr;

    bool m_daemonMode = false;
};

#endif // APPLICATIONCONTEXT_H