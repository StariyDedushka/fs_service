#include "applicationcontext.h"
#include "exportdatafrombytes.h"
#include "serialportmanager.h"
#include "exportcsv.h"
#include "logging.h"
#include "applicationconfiguration.h"
#include "viewmodels/tablemodelintervals.h"
#include "viewmodels/tablemodelviolations.h"

ApplicationContext::ApplicationContext() {
    loggerPtr  =  std::make_unique<Logger>();
    deviceInfoPtr  =  DeviceInfoStorage::instance();
    configPtr  =  std::make_unique<ApplicationConfiguration>();
    csvExporterPtr  =  std::make_unique<ExportCSV>();
    serialManagerPtr  =  std::make_unique<SerialPortManager>();
    initializeQmlTypes();
}

ApplicationContext::~ApplicationContext() {
    delete deviceInfoPtr;
}

// Регистрация контекста для QML
void ApplicationContext::registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context) {
    m_engine  =  &engine;
    engine.rootContext()->setContextProperty("appContext", &context);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
}

void ApplicationContext::initializeQmlTypes() {
    qmlRegisterType<TableModelIntervals>("fs_service.ViewModels", 1, 0, "TableModelIntervals");
    qmlRegisterType<TableModelViolations>("fs_service.ViewModels", 1, 0, "TableModelViolations");
}

