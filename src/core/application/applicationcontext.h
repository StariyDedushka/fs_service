#include <QtCore>
#include <QtQmlCore/QtQmlCore>
#include <QQmlApplicationEngine>

/**
 * @brief The ApplicationContext class manages instances of objects
 * @details This class manages the lifetime and interaction of all the business logic in the application. It's main purpose is to allow easy
 * connections for communication within business logic
 */

class ExportDataFromBytes;
class AbstractSerialManager;
class ExportCSV;
class Journal;
class ApplicationConfiguration;
class DeviceInfoStorage;
class Logger;
class TableModelIntervals;

class ApplicationContext : public QObject {

    Q_OBJECT
    // Q_PROPERTY(ApplicationConfiguration *config READ config CONSTANT)
    // Q_PROPERTY(Logger *logger READ logger CONSTANT)
    // Q_PROPERTY(DeviceInfoStorage *deviceInfo READ deviceInfo CONSTANT)

public:
    ApplicationContext();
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
     * @brief device info storage getter
     * @return unmanaged pointer to DeviceInfoStorage service class
     */
    AbstractSerialManager *serialManager() const { return serialManagerPtr.get(); }

    /**
     * @brief setProperty
     * @details sets a custom property in the QML engine. Allows to interact with a model from QML
     */
    void initializeQmlTypes();

private:
    // singleton services
    DeviceInfoStorage *deviceInfoPtr;
    std::unique_ptr<ApplicationConfiguration> configPtr;
    std::unique_ptr<Logger> loggerPtr;
    std::unique_ptr<ExportCSV> csvExporterPtr;
    std::unique_ptr<AbstractSerialManager> serialManagerPtr;
    QQmlApplicationEngine *m_engine;


};
