#include "applicationcontext.h"
#include "exportdatafrombytes.h"
#include "serialportmanager.h"
#include "exportcsv.h"
#include "journal.h"
#include "logging.h"
#include "applicationconfiguration.h"

ApplicationContext::ApplicationContext() {

}
// Регистрация контекста для QML
void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context) {
    engine.rootContext()->setContextProperty("appContext", &context);
}
