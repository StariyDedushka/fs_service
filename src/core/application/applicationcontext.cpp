#include "applicationcontext.h"
#include "exportdatafrombytes.h"
#include "serialportmanager.h"
#include "exportcsv.h"
#include "journal.h"
#include "logging.h"
#include "applicationconfiguration.h"

ApplicationContext::ApplicationContext() {
    loggerPtr = std::make_unique<Logger>();
    deviceInfoPtr = DeviceInfoStorage::instance();
    configPtr = std::make_unique<ApplicationConfiguration>();
    csvExporterPtr = std::make_unique<ExportCSV>();
    serialManagerPtr = std::make_unique<SerialPortManager>();
}

ApplicationContext::~ApplicationContext() {
    delete deviceInfoPtr;
}

// Регистрация контекста для QML
void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context) {
    engine.rootContext()->setContextProperty("appContext", &context);
}
