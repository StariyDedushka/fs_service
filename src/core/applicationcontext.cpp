#include "applicationcontext.h"

ApplicationContext::ApplicationContext() {

}
// Регистрация контекста для QML
void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context) {
    engine.rootContext()->setContextProperty("appContext", &context);
}
