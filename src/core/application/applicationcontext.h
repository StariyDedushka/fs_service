#ifndef APPLICATIONCONTEXT_H
#define APPLICATIONCONTEXT_H

#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>
#include "../services/serial/serialsi3kmanager.h"
#include "../services/serial/serial1xxmanager.h"
#include "iserialmanager.h"
#include <QThread>


/**
 * @brief The ApplicationContext class manages instances of objects
 * @details This class manages the lifetime and interaction of all the business logic in the application. It's main purpose is to allow easy
 * connections for communication within business logic
 */

class ExportDataFromBytes;
class ExportCSV;
class Journal;
class ApplicationConfiguration;
class DeviceInfoStorage;
class Logger;
class TableModelIntervals;
// class ISerialManager;
class SerialManagerFactory;

// Q_DECLARE_OPAQUE_POINTER(SerialSi3kManager*)
// Q_DECLARE_OPAQUE_POINTER(Serial1xxManager*)

class ApplicationContext : public QObject {

    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(ISerialManager* serialSi3kMgr READ serialSi3k CONSTANT FINAL)
    Q_PROPERTY(ISerialManager* serial1xxMgr READ serial1xx CONSTANT FINAL)

public:
    ApplicationContext(QObject *parent = nullptr);
    ~ApplicationContext();
    /**
     * @brief registerContextToQml
     * @details registers this class in the QML engine for it to be available from the QML files
     * @param QML engine to register this class in
     * @param context object to register in the QML engine
     */
    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);

    /**
     * @brief config getter
     * @return managed pointer to ApplicationConfiguration service class
     */
    ApplicationConfiguration *config() const { return configPtr.get(); }

    /**
     * @brief ExportCSV getter
     * @return managed pointer to ExportSCV service class
     */

    ExportCSV *csvExporter() const { return csvExporterPtr.get(); }

    /**
     * @brief logger getter
     * @return managed pointer to Logger service class
     */

    Logger *logger() const { return loggerPtr.get(); }

    /**
     * @brief device info storage getter
     * @return unmanaged pointer to DeviceInfoStorage service class
     */
    DeviceInfoStorage *deviceInfo() const { return deviceInfoPtr; }

    /**
     * @brief 1xx serial manager getter
     * @return raw ptr to the serial manager object
     */
    ISerialManager *serial1xx() const { return serial1xxPtr.get(); }

    /**
     * @brief si3k serial manager getter
     * @return raw ptr to the serial manager object
     */
    ISerialManager *serialSi3k() const { return serialSi3kPtr.get(); }


    /**
     * @brief setProperty
     * @details sets a custom property in the QML engine. Allows to interact with a model from QML
     */
    void initializeQmlTypes();

    /**
     * @brief setSerialFactory
     * @param factory that will produce and maintain Serial1xx and SerialSi3k managers
     */
    void setSerialFactory(SerialManagerFactory *factory);
    void init();
private:
    // singleton services
    DeviceInfoStorage *deviceInfoPtr;
    // QThread *workerThread;
    std::unique_ptr<ApplicationConfiguration> configPtr;
    std::unique_ptr<Logger> loggerPtr;
    std::unique_ptr<ExportCSV> csvExporterPtr;
    std::unique_ptr<Serial1xxManager> serial1xxPtr;
    std::unique_ptr<SerialSi3kManager> serialSi3kPtr;
    std::unique_ptr<SerialManagerFactory> serialFactory;
    QQmlApplicationEngine *m_engine;


};

#endif
