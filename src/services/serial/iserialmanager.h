#ifndef ISERIALPORTMANAGER_H
#define ISERIALPORTMANAGER_H

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

class ISerialManager : public QObject
{
  Q_OBJECT
  QML_INTERFACE
  QML_UNCREATABLE("This is an interface for serial managers")

public:
    ISerialManager() = default;
    ~ISerialManager() = default;
    virtual bool connectionStatus() const = 0;

public slots:
  // Connection management:
    virtual bool auto_search_com_ports() = 0; // Automatically searches for available COM ports.
    virtual void manualPortConnect() = 0; // Manually connects to a specified port.
    virtual void closeSerialPort() = 0; // Closes the current serial port connection.

    virtual void writeDateTime() = 0; // Writes date and time to the device.
    virtual void readDateTimeFromDevice() = 0; // Reads date and time from the device.
    virtual void readFwVersion() = 0; // read firmware version of the device
    virtual void saveSettings() = 0; // Saves current settings on device(use for apply new control settings on device).
    virtual void getAllData() = 0;
    virtual bool askSerialPort() = 0; // Device confirm.

private slots:
    virtual void getBlock() = 0; // Retrieves a block of data.
    virtual void readSerialNumber() = 0; // Reads the serial number of the device.
    virtual void updateData() = 0;

signals:
    void deviceFound(const QString& name);
    void deviceDisconnected(const QString& name);

protected:
    virtual void resetSpeed() = 0; // Resets the speed settings.

  /**
   * @brief initComPort
   * @details initializes the COM port with values correct for the current device
   */
    virtual void initComPort() = 0;
};

#endif // ISERIALPORTMANAGER_H
