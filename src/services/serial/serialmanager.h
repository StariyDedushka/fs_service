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
    QString protocolType() const;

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
    void writeAllSettings();

    void readMeasureInterval();
    void readStartDelay();
    void readDateTimeFromDevice();
    void readFirmwareVersion();
    void readLogs();
    void readControlRange();
    void readTimezone();
    void readInspections();
    void updateAllData();

private slots:
    // void readInspectionsSize();

    bool identifyDevice();


private slots:
    void readSerialNumber();
    void handleReadyRead();
    void handlePortError(QSerialPort::SerialPortError error);

private:
    void sendCommand(const QByteArray &command);
    QByteArray sendCommandAndWait(const QByteArray &command,
                                  int interPacketTimeoutMs = 100,
                                  int globalTimeoutMs = 20000);
    void delay(int milliseconds);
    void updateDeviceInfo();
    void dumpLogsRaw(const QByteArray& raw);

    QSerialPort *m_serialPort = nullptr;
    std::unique_ptr<AbstractSerialProtocol> m_protocol;
    UnifiedInfoStorage *m_storage = nullptr;

    QByteArray m_receivedData;
    QByteArray m_responseBuffer;
    uint8_t m_repeatTimes = 0;
    bool m_dataDownloaded = false;
    bool m_waitingForResponse = false;
    bool m_responseReady = false;

    QTimer m_interPacketTimer;
    QTimer m_globalTimeoutTimer;
    QMutex m_mutex;

signals:
    void readingFinished();
    void serialNumberReadFinished(const QString &sn);
    void firmwareVersionReadFinished(const QString &version);
    void controlRangeReadFinished(const QString &field, int min, int max);
    void logDataReady(const QVector<Data::LogPoint> &data);
    void logsReadStarted();
    void logsReadFinished();
    void timezoneReadFinished();
    void inspectionsReadFinished();
    void startDelayReadFinished();
    void intervalReadFinished();
    void dataReady();
    // Сигналы подключения
    void deviceFound(const QString &name);
    void deviceDisconnected(const QString &name);
    void connected();
    void failedToConnect();
};
#endif