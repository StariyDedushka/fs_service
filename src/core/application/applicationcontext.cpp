#include "applicationcontext.h"
#include "exportdatafrombytes.h"
#include "exportcsv.h"
#include "logging.h"
#include "applicationconfiguration.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"
#include "serialmanagerfactory.h"

ApplicationContext::ApplicationContext(QObject *parent)
    : QObject(parent)
{
    loggerPtr = std::make_unique<Logger>();
    deviceInfoPtr = DeviceInfoStorage::instance();
    configPtr = std::make_unique<ApplicationConfiguration>();
    csvExporterPtr = std::make_unique<ExportCSV>();
    serial1xxPtr = std::make_unique<Serial1xxManager>();
    serialSi3kPtr = std::make_unique<SerialSi3kManager>();
    serialFactory = std::make_unique<SerialManagerFactory>();
    initializeQmlTypes();
    // workerThread = new QThread(this);
    // serial1xxPtr->moveToThread(workerThread);
    // serialSi3kPtr->moveToThread(workerThread);
    // serialFactory->moveToThread(workerThread);

    // Register managers in the factory if it exists
    if (serialFactory) {
        serialFactory->registerManager("si3k", serialSi3kPtr.get());
        serialFactory->registerManager("1xx", serial1xxPtr.get());
    }
}

ApplicationContext::~ApplicationContext() {
    delete deviceInfoPtr;
}

Q_IMPORT_QML_PLUGIN(fs_service_StoragePlugin)
// Registering content to qml
void ApplicationContext::registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context) {
    m_engine = &engine;
    engine.rootContext()->setContextProperty("appContext", &context);
    engine.addImportPath(QStringLiteral("qrc:/qml"));
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
}

void ApplicationContext::initializeQmlTypes() {
    qmlRegisterType<TableModelIntervals>("fs_service.ViewModels", 1, 0, "TableModelIntervals");
    qmlRegisterType<TableModelViolations>("fs_service.ViewModels", 1, 0, "TableModelViolations");
    qmlRegisterType<SerialSi3kManager>("fs_service.Serial", 1, 0, "Si3kManager");
    qmlRegisterType<Serial1xxManager>("fs_service.Serial", 1, 0, "Si1xxManager");
    // qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "DeviceInfo", deviceInfoPtr);
    qmlRegisterSingletonInstance("fs_service.Services", 1, 0, "SerialFactory", serialFactory.get());
    // qmlRegisterInterface<ISerialManager>("fs_service.Serial", "ISerialManager");
}

