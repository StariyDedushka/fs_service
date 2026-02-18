// This class manages communication with a device via a serial port.
// It handles tasks such as port discovery, connecting to the device,
// sending and receiving data, and managing various settings.
// The class provides methods to control and retrieve information
// from the device, including temperature, humidity, volume level, and more.

#ifndef SERIALSI3KMANAGER_H
#define SERIALSI3KMANAGER_H

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QEventLoop>
#include <QTimer>
#include <QtMath>
#include <utility>
#include <QMutex>
#include <QWaitCondition>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QFile>

#include "logging.h"
#include "globaldefines.h"
#include "data_structures.h"
#include "iserialmanager.h"
#include "deviceinfostorage.h"

class SerialSi3kManager : public ISerialManager
{
  Q_OBJECT
  QML_ELEMENT

public:

  SerialSi3kManager();

  ~SerialSi3kManager();

  // Getters:
  Q_INVOKABLE QString getPortName() const;
  uint8_t getPortNumber() const;
  Q_INVOKABLE bool getConnectStatus() const;

  // receiving logs
  /**
   * @brief askLogSize
   * @details retrieves the size of logs stored in the device
   * @return retrieved logs' size
   */
  uint askLogSize();
  /**
   * @brief readLogs
   * @details reads contents of logs stored in the device and saves them
   */
  void readLogs();
  /**
   * @brief readInspectionsSize
   * @details reads human inspections dataset size
   * @return inspections size
   */
  int readInspectionsSize();
  /**
   * @brief readInspections
   * @details reads human inspections dataset
   */
  void readInspections();
  /**
   * @brief readTimezone
   * @details reads the timezone {London+value} stored in the device
   * @return
   */
  void readTimezone();

  /**
   * @brief read temperature range the device is currently using
   */
  void readTempRanges();

  /**
   * @brief writeTempRanges writes a temperature range selected in the UI
   */
  void writeTempRanges();

  /**
   * @brief send a command and wait for bytes written and response from device
   * @param cmd is the command header to send
   * @param interPacketTimeoutMs maximum timeout between two packets received from device. Made as automatic data stream breaking mechanism
   * @param globalTimeout maximum timeout for receiving all packets from device
   * @return
   */
  QByteArray sendCommandAndWait(const QByteArray& cmd, int interPacketTimeoutMs = 100, int globalTimeout = 20000);
  /**
   * @brief send a command and wait for bytes written
   * @param cmd is the command header to send
   */
  void sendCommand(const QByteArray& cmd);

  // Public member to hold the process bar value.
  uint32_t processBarValue = 0;

  // Array to manage control settings for the device.
  bool controllSettings[9] { false };
  std::array<std::pair<int, int>, 4> tempRanges { std::make_pair(2, 8), std::make_pair(8, 15), std::make_pair(15, 25), std::make_pair(25, 30)};


public slots:
  // Connection management:
  Q_INVOKABLE void auto_search_com_ports() override; // Automatically searches for available COM ports.
  void manualPortConnect() override; // Manually connects to a specified port.
  Q_INVOKABLE void closeSerialPort() override; // Closes the current serial port connection.

  // Setters:
  void setHighBaudRate(); // Sets the baud rate to a high value(230000baud) on both sides.
  // void setVerificationDate();
  // void setControlRange();

  // Getters:
  // void getTempHumid(); // Retrieves temperature and humidity data from device.
  // void getVolumeLevel();
  // void getVerificationDate();
  // void getControlRange();
  void getAllData(); // Retrieves all available data from the device.
  void getBlockSize();

  // Other public slots:
  // void writeControlSettings(); // Writes control settings to the device.
  void writeDateTime() override; // Writes date and time to the device.
  void readDateTimeFromDevice() override;  // Reads date and time from the device.
  void readFwVersion() override;
  void saveSettings() override; // Saves current settings on device(use for apply new control settings on device).
  void setPort(const uint8_t &Nport);

private slots:
  void getBlock() override; // Retrieves a block of data.
  // void createButtonsMaskByte(); // Creates a byte mask for button control.
  void readSnDevice() override; // Reads the serial number of the device.
  // void writeData(const QByteArray &data); // Writes data to the device.
  void updateData() override;
  void statusUpdate(const bool &status); // Updates the connection status.
  void readFlashAddr(const uint8_t cmd, const uint8_t lng, const uint8_t addr, const int byteCount); // Reads data from eeprom memory.
  void writeToFlashByte(const uint8_t address, const int8_t byte); // Writes a byte to eeprom memory.
  void handlePortError(QSerialPort::SerialPortError error);
  void onDataReceived();
  /**
   * @brief clear received data once
   */
  // void controlSettings();
  // void controlSettings211();

signals:
    void dataReady();
    void logDataReady(const QVector<Data::LogPoint>& data);
    void blockDataReady();
    void verificationDateRecorded();
    void logsReadFinished();
    void timezoneReadFinished();
    void inspectionsReadFinished();
    void tempRangesReadFinished(std::pair<int, int> range);
    void readingFinished();
    void logsReadStarted();

private:
  uint8_t BcdToByte(uint8_t Value); // Converts BCD to byte format.
  uint8_t ByteToBcd(uint8_t Value); // Converts byte to BCD format.
  uint16_t exportBits(QByteArray &data, uint8_t &startBit, uint8_t bitLength, uint32_t iter); // Exports bits from data.
  void filterRecords(QVector<Data::LogPoint>& data);
  void resetSpeed() override; // Resets the speed settings.
  bool askSerialPort() override; // Device confirm.
  bool isConnected; // Indicates the connection status of the serial port.
  void cancelWait();
  void dumpLogs(const QVector<Data::LogPoint>& data);
  void dumpLogsBinary(const QByteArray& data);
  std::optional<quint32> getLogSize();
  Data::LogPoint decodeRecord(quint8 b0, quint8 b1);
  QVector<Data::LogPoint> decodeLog(const QByteArray& raw);
  QVector<Data::LogPoint> decodeLogOffset(const QByteArray& raw, int byteOffset);
  int scoreRecords(const QVector<Data::LogPoint>& v);
  QVector<Data::LogPoint> decodeWithAutoAlign(const QByteArray& raw, int chosenOffset);


  /**
   * @brief initComPort
   * @details initializes the COM port with values correct for the current device
   */
  void initComPort() override;
  QByteArray createCommand(uint8_t cmd, uint8_t data_1, uint8_t data_2); // Creates a correct command for device.

  QSerialPort *serial;
  QByteArray responseBuffer; // Holds received data.
  DeviceInfoStorage &storage;
  QTimer interPacketTimer;
  QTimer globalTimeoutTimer;
  QTimer readDelayTimer; // polls incoming data buffer to lower CPU load
  QEventLoop *activeLoop = nullptr;
  QMutex mutex;
  uint8_t repeatTimes = 0;
  bool waitingForResponse = false;
  bool responseReady = false;
};

#endif // SERIALPORTMANAGER_H
