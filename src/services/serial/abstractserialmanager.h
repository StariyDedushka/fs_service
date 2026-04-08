#ifndef ISERIALPORTMANAGER_H
#define ISERIALPORTMANAGER_H

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>
#include "data_structures.h"

class AbstractSerialManager : public QObject
{
  Q_OBJECT
  QML_INTERFACE
  QML_UNCREATABLE("This is an interface for serial managers")

public:
    virtual bool connectionStatus() const = 0;

public slots:
  // Connection management:
    virtual bool auto_search_com_ports() = 0; // Automatically searches for available COM ports.
    virtual void manualPortConnect() = 0; // Manually connects to a specified port.
    virtual void closeSerialPort() = 0; // Closes the current serial port connection.

    virtual void writeDateTime() = 0; // Writes date and time to the device.
    virtual void writeControlRange() = 0; // writes control ranges to device
    virtual void writeAcceptableViolationTime() = 0; // write max time before a violation of ranges is registered
    virtual void writeMeasureInterval() = 0; // writes time between measurements
    virtual void readMeasureInterval() = 0;
    virtual void writeStartDelay() = 0;
    virtual void readStartDelay() = 0;
    virtual void readDateTimeFromDevice() = 0; // Reads date and time from the device.
    virtual void readFwVersion() = 0; // read firmware version of the device
    virtual bool askSerialPort() = 0; // Device confirm.
    virtual void updateData() = 0;
    virtual void writeAllSettings() = 0;

private slots:
    virtual void readSerialNumber() = 0; // Reads the serial number of the device.

signals:
    void deviceFound(const QString& name);
    void deviceDisconnected(const QString& name);
    void snReadFinished(const QString& sn); // serial number reading finished
    void fwVersionReadFinished(const QString& fwVersion); // firmware version reading finished
    void verificationDateRecorded();
    void logsReadFinished();
    void logDataReady(QVector<Data::LogPoint> data);
    void timezoneReadFinished();
    void inspectionsReadFinished();
    void controlRangeReadFinished(const QString& field, int min, int max);
    void readingFinished();
    void logsReadStarted();
    void failedToConnect();
<<<<<<< HEAD:src/services/serial/iserialmanager.h
<<<<<<< HEAD
<<<<<<< HEAD
    void measureIntervalReadFinished();
    void startDelayReadFinished();
=======
    void connected();
    // void startDelayReadFinished();
    // void intervalReadFinished();
>>>>>>> dev1
=======
    void connected();
    void startDelayReadFinished();
    void intervalReadFinished();
>>>>>>> dev1
=======
    void connected();
    void startDelayReadFinished();
    void intervalReadFinished();
>>>>>>> dev1:src/services/serial/abstractserialmanager.h

protected:

  /**
   * @brief initComPort
   * @details initializes the COM port with values correct for the current device
   */
    virtual void initComPort() = 0;
};

#endif // ISERIALPORTMANAGER_H
