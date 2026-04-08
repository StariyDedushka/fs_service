// This class manages communication with a device via a serial port.
// It handles tasks such as port discovery, connecting to the device,
// sending and receiving data, and managing various settings.
// The class provides methods to control and retrieve information
// from the device, including temperature, humidity, volume level, and more.

#ifndef SERIAL1XXMANAGER_H
#define SERIAL1XXMANAGER_H

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QEventLoop>
#include <QTimer>
#include <QtMath>
#include <utility>

#include "logging.h"
#include "globaldefines.h"
#include "abstractserialmanager.h"
#include "abstractinfostorage.h"

class Serial1xxManager : public AbstractSerialManager
{
  Q_OBJECT

public:
  Serial1xxManager(AbstractInfoStorage* storage);

  ~Serial1xxManager();

  // Getters:
  QString getPortName() const;
  uint8_t getPortNumber() const;
  Q_INVOKABLE virtual bool connectionStatus() const override { return serial->isOpen(); }

  // receiving logs
  int askLogSize();
  void readLogs();
  int readInspections();
  int readTimezone();
  void terminateConnection();
  /**
   * @brief waitForAnswer
   * @details starts event loop to wait for the connected device to answer a command
   */
  void waitForAnswer();

  // Public member to hold the process bar value.
  uint32_t processBarValue = 0;

  // Array to manage control settings for the device.
  bool controllSettings[9] { false };

public slots:
  // Connection management:
  bool auto_search_com_ports() override; // Automatically searches for available COM ports.
  void manualPortConnect() override; // Manually connects to a specified port.
  void closeSerialPort() override; // Closes the current serial port connection.

  // Setters:
  void setHighBaudRate(); // Sets the baud rate to a high value(230000baud) on both sides.
  void setVerificationDate();
  void setVolumeLevel(uint8_t level);
  void writeControlRange() override;
    void writeAcceptableViolationTime() override; // write max time before a violation of ranges is registered
    void writeMeasureInterval() override; // writes time between measurements
  void writeStartDelay() override;
  void readStartDelay() override;
  void readMeasureInterval() override;

  // Getters:
  void getTempHumid(); // Retrieves temperature and humidity data from device.
  void getVolumeLevel();
  void getVerificationDate();
  void getControlRange();
  void getAllData(); // Retrieves all available data from the device.
  void getBlockSize();
    void readDateTimeFromDevice() override; // Reads date and time from the device.

  // Other public slots:
  void handleReadyRead(); // Handles incoming data when the serial port is ready to read.
  void writeControlSettings(); // Writes control settings to the device.
  void writeDateTime() override; // Writes date and time to the device.
  void readFwVersion() override;
  void saveSettings(); // Saves current settings on device(use for apply new control settings on device).
  void setPort(const uint8_t &Nport);
  void updateData() override;
  Q_INVOKABLE void writeAllSettings() override;

private slots:
  void getBlock(); // Retrieves a block of data.
  void createButtonsMaskByte(); // Creates a byte mask for button control.
  void readSerialNumber() override; // Reads the serial number of the device.
  void writeData(const QByteArray &data); // Writes data to the device.
  void statusUpdate(const bool &status); // Updates the connection status.
  void readFlashAddr(const uint8_t cmd, const uint8_t lng, const uint8_t addr, const int byteCount); // Reads data from eeprom memory.
  void writeToFlashByte(const uint8_t address, const int8_t byte); // Writes a byte to eeprom memory.
  void controlSettings();
  void controlSettings211();

signals:
  void dataReady();
  void blockDataReady();
  void verificationDateRecorded();
  void deviceFound(const QString& name);
  void deviceDisconnected(const QString& name);

private:
  uint8_t BcdToByte(uint8_t Value); // Converts BCD to byte format.
  uint8_t ByteToBcd(uint8_t Value); // Converts byte to BCD format.
  uint8_t repeatTimes = 0;
  uint16_t exportBits(QByteArray &data, uint8_t &startBit, uint8_t bitLength, uint32_t iter); // Exports bits from data.
  void resetSpeed(); // Resets the speed settings.
  void delay(int milliseconds);
  bool askSerialPort() override; // Device confirm.
  bool isConnected; // Indicates the connection status of the serial port.

  /**
   * @brief initComPort
   * @details initializes the COM port with values correct for the current device
   */
  void initComPort() override;
  QSerialPort *serial;
  QByteArray receivedData; // Holds received data.
  bool dataDownloaded;
  QByteArray createCommand(uint8_t cmd, uint8_t data_1, uint8_t data_2);
<<<<<<< HEAD
  IInfoStorage *storage;
=======
  AbstractInfoStorage *storage;
>>>>>>> dev1
};

#endif // SERIALPORTMANAGER_H
