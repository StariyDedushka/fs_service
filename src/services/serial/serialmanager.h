// serialmanager.h
#ifndef SERIALMANAGER_H
#define SERIALMANAGER_H

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>
#include <QElapsedTimer>
#include <QDeadlineTimer>
#include <memory>
#include "abstractserialprotocol.h"
#include "unifiedinfostorage.h"
#include "logging.h"

class SerialManager : public QObject
{
    Q_OBJECT

public:
    explicit SerialManager(/*Si3kRangeTableHandler *handler,*/ UnifiedInfoStorage *storage, QObject *parent = nullptr);
    ~SerialManager() override;

    void setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol);
    AbstractSerialProtocol* protocol() const { return m_protocol.get(); }
    QString type() const;
    uint8_t portNumber() const;
    void clear() { m_serialPort->clear(); }
    void flush() { m_serialPort->flush(); }
    void setPortOpen(const QString& port);

    void initComPort();
    bool autoSearchComPorts();
    void manualPortConnect();
    void closeSerialPort();
    bool isConnected() const { return m_serialPort && m_serialPort->isOpen(); }

    QByteArray requestData(const QByteArray &command,
                           int interPacketTimeoutMs = 50,
                           int globalTimeoutMs = 500);
    QList<QByteArray> splitCommands(const QByteArray& commands);
    void sendCommands(const QByteArray &commands);
    bool tryRecoverFromSpeedConflict();

public slots:
    void updateAllData();

    void readDateTimeFromDevice();
    void readFirmwareVersion();
    void readSerialNumber();
    void readLogs();
    void readControlRange();
    void readControlFlags();
    void readControlRanges();
    void readTimezone();
    void readMeasureInterval();
    void readStartDelay();
    void readInspectionDate();
    void readDeviceState();
    void readTempHumid();

    void writeDateTime();
    void writeControlRange();
    void writeMeasureInterval();
    void writeStartDelay();
    void writeInspectionDate();
    void writeAllSettings();

signals:
    // void connected();
    void disconnected();
    void failedToConnect();
    void deviceFound(const QString &type, const QString& port);
    // void deviceDisconnected(const QString &type);
    void readingStarted();
    void readingFinished();
    void logsReadStarted();
    void logsReadFinished();
    void logDataReady(const ProcessedLogBatch& data);
    void dateTimeReadFinished();
    void firmwareVersionReadFinished(const QString &version);
    void serialNumberReadFinished(const QString &sn);
    void timezoneReadFinished();
    void intervalReadFinished();
    void startDelayReadFinished();
    void inspectionDatesReadFinished();
    void controlRangeReadFinished(Sensors::ReadingType type, int lower, int upper);
    void allControlRangesReadFinished();
    void settingsWriteFinished();

private slots:
    void setupPollTimer();
    void stopPollTimer();
    void handleReadyRead();
    void handlePortError(QSerialPort::SerialPortError error);


private:
    bool pollPorts();
    bool identifyDevice();
    void setHighBaudRate();
    void resetSpeed();
    void dumpLogsRaw(const QByteArray& raw);
    void delay(int milliseconds);

    QSerialPort *m_serialPort = nullptr;

    // Si3kRangeTableHandler *m_si3kHandler = nullptr;
    std::unique_ptr<AbstractSerialProtocol> m_protocol;
    UnifiedInfoStorage *m_storage = nullptr;
    QTimer *m_pollTimer = nullptr;
};

#endif // SERIALMANAGER_H