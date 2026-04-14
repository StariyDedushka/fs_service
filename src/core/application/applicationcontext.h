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
#include "abstractserialmanager.h"
#include "abstractinfostorage.h"
#include "abstractexporttable.h"
#include "exportdispatcher.h"
#include "unifiedinfostorage.h"
#include "databridge.h"
#include "exporttable1xx.h"
#include "exporttable2xx.h"
#include "exporttablesi3k.h"

class ApplicationConfiguration;
class DeviceInfoDispatcher;
class Logger;
class TableModelIntervals;
class SerialManagerDispatcher;
class DataBridge;
class DaemonCore;
class SerialSignalProxy;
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
    std::unique_ptr<SerialManagerDispatcher> m_serialDispatcher;
    std::unique_ptr<DeviceInfoDispatcher> m_infoDispatcher;
    std::unique_ptr<ExportDispatcher> m_exportDispatcher;

    // Экспортёры (остаются специфичными для типов устройств)
    std::unique_ptr<ExportTable1xx> m_exportTable1xx;
    std::unique_ptr<ExportTable2xx> m_exportTable2xx;
    std::unique_ptr<ExportTableSi3k> m_exportTableSi3k;

    // Единый менеджер (один вместо двух)
    std::unique_ptr<SerialManager> m_serialManager;

    // Прокси для QML
    std::unique_ptr<SerialSignalProxy> m_serialProxy;
    std::unique_ptr<ExporterSignalProxy> m_exporterProxy;
    std::unique_ptr<DataBridge> m_dataBridge;

    // Конфигурация и вспомогательные компоненты
    std::unique_ptr<ApplicationConfiguration> m_config;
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