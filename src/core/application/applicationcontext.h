#include <QtCore>
#include <QtQmlCore/QtQmlCore>

/**
 * @brief The ApplicationContext class manages instances of objects
 * @details This class manages the lifetime and interaction of all the business logic in the application. It's main purpose is to allow easy
 * connections for communication within business logic
 */

class ExportDataFromBytes;
class SerialPortManager;
class ExportCSV;
class Journal;
class ApplicationConfiguration;
class DeviceInfoStorage;
class Logger;

class ApplicationContext : public QObject {

    Q_OBJECT
    Q_PROPERTY(ApplicationConfiguration *config READ config CONSTANT)
    Q_PROPERTY(Logger *logger READ logger CONSTANT)
    Q_PROPERTY(DeviceInfoStorage *deviceInfo READ deviceInfo CONSTANT)

private:

    /**
     * @brief config getter
     * @return managed pointer to ApplicationConfiguration service class
     */
    ApplicationConfiguration *config() const { return configObj.get(); }

    /**
     * @brief logger getter
     * @return managed pointer to Logger service class
     */

    Logger *logger() const { return loggerObj.get(); }

    /**
     * @brief device info storage getter
     * @return managed pointer to DeviceInfoStorage service class
     */
    DeviceInfoStorage *deviceInfo() const { return deviceInfoObj.get(); }

    // singleton services
    std::unique_ptr<DeviceInfoStorage> deviceInfoObj;
    std::unique_ptr<ApplicationConfiguration> configObj;
    std::unique_ptr<Logger> loggerObj;

    Q_INVOKABLE Journal *createJournal();
    Q_INVOKABLE ExportCSV *createCsvExporter();
    Q_INVOKABLE SerialPortManager *createSerialManager();
    Q_INVOKABLE ExportDataFromBytes *createBinaryExporter();

public:
    ApplicationContext();
    ~ApplicationContext();
    void registerContextToQml(QQmlApplicationEngine &engine, ApplicationContext &context);

};
