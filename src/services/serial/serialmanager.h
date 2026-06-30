// serialmanager.h
#ifndef SERIALMANAGER_H
#define SERIALMANAGER_H

#include <QSerialPort>
#include <QTimer>
#include <QMutex>
#include <memory>
#include "unifiedinfostorage.h"
#include "abstractserialprotocol.h"
#include <QSerialPortInfo>
#include <QDeadlineTimer>
#include <QtEndian>
#include "logging.h"
#include "data_structures.h"

class AbstractSerialProtocol;

class SerialManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit SerialManager(UnifiedInfoStorage *storage, QObject *parent = nullptr);
    ~SerialManager();

    void setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol);
    AbstractSerialProtocol* protocol() const { return m_protocol.get(); }
    QString type() const;

    bool isConnected() const { return m_serialPort->isOpen(); }
    QString portName() const { return m_serialPort->portName(); }
    uint8_t portNumber() const;

    QSerialPort* serialPort() const { return m_serialPort; }
    QByteArray getReceivedData() const { return m_receivedData; }
    UnifiedInfoStorage* getStorage() const { return m_storage; }
    void readFlashAddr(uint8_t cmd, uint8_t lng, uint8_t addr, int byteCount);
    void waitForAnswer(int timeoutMs = 500);

public slots:
    bool autoSearchComPorts();
    void manualPortConnect();
    void closeSerialPort();
    void initComPort();

    void writeDateTime();
    void writeControlRange();
    void writeAcceptableViolationTime();
    void writeMeasureInterval();
    void writeStartDelay();
    void writeVerificationDate();
    void writeAllSettings();

    void readMeasureInterval();
    void readStartDelay();
    void readDateTimeFromDevice();
    void readFirmwareVersion();
    void readLogs();
    void readControlFlags();
    void readControlRange();
    void readTimezone();
    void readVerificationDate();
    void readTempHumid();
    void readDeviceState();
    void updateAllData();

private slots:
    // void readVerificationDateSize();

    bool identifyDevice();


private slots:
    void readSerialNumber();
    void handleReadyRead();
    void handlePortError(QSerialPort::SerialPortError error);
    void setupPollTimer(const QString& name);
    void stopPollTimer(const QString& name);

private:
    void setHighBaudRate();
    void resetSpeed();
    /**
     * @brief sendCommands
     * @param commands - concatenated set of command bytes
     * @details sends a set of commands that gets split into individual commands procedurally by the first byte 0xF0
     *
     */
    void sendCommands(const QByteArray &commands);
    /**
     * @brief requestData
     * @param command bytes formed via the active protocol
     * @param interPacketTimeoutMs is the maximum time between data sent to the device. If the deadline expires the command
     * is considered complete and the loop ends
     * @param globalTimeoutMs is the maximum time to wait before the data receival is considered failed
     * @return
     */
    QByteArray requestData(const QByteArray &command,
                                  int interPacketTimeoutMs = 100,
                                  int globalTimeoutMs = 20000);
    /**
     * @brief splitCommands
     * @param commands that are concatenated into a single array
     * @details splits the argument into several separate commands that all get sent individually
     * @return
     */
    QList<QByteArray> splitCommands(const QByteArray& commands);
    void delay(int milliseconds);
    void updateDeviceInfo();
    void dumpLogsRaw(const QByteArray& raw);
    void readControlRanges();

    QSerialPort *m_serialPort = nullptr;
    std::unique_ptr<AbstractSerialProtocol> m_protocol;
    UnifiedInfoStorage *m_storage = nullptr;

    QByteArray m_receivedData;
    QByteArray m_responseBuffer;
    uint8_t m_repeatTimes = 0;
    bool m_dataDownloaded = false;
    bool m_waitingForResponse = false;
    bool m_responseReady = false;

    // polls the device for live temperature and humidity data updates
    QTimer *m_pollTimer = nullptr;
    QTimer m_interPacketTimer;
    QTimer m_globalTimeoutTimer;
    QMutex m_mutex;

signals:
    void readingStarted();
    void readingFinished();
    void serialNumberReadFinished(const QString &sn);
    void firmwareVersionReadFinished(const QString &version);
    void controlRangeReadFinished(Sensors::ReadingType type, int min, int max);
    void logDataReady(const QVector<Data::LogPoint> &data);
    void logsReadStarted();
    void logsReadFinished();
    void timezoneReadFinished();
    void verificationDateReadFinished();
    void startDelayReadFinished();
    void intervalReadFinished();
    void dataReady();
    void dateTimeReadFinished();
    void allControlRangesReadFinished();
    // Сигналы подключения
    void deviceFound(const QString &name);
    void deviceDisconnected(const QString &name);
    void connected();
    void failedToConnect();
};
#endif