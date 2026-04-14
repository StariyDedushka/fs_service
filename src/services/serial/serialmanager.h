// serialmanager.h
#ifndef SERIALMANAGER_H
#define SERIALMANAGER_H

#include "abstractserialmanager.h"
#include <QSerialPort>
#include <QTimer>
#include <QMutex>
#include <memory>

class AbstractSerialProtocol;
class AbstractInfoStorage;

class SerialManager : public AbstractSerialManager
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit SerialManager(AbstractInfoStorage *storage, QObject *parent = nullptr);
    ~SerialManager() override;

    void setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol);
    AbstractSerialProtocol* protocol() const { return m_protocol.get(); }
    QString protocolType() const;

    bool isConnected() const override { return m_serialPort->isOpen(); }
    QString portName() const override { return m_serialPort->portName(); }
    uint8_t portNumber() const override;

    QSerialPort* serialPort() const { return m_serialPort; }
    QByteArray getReceivedData() const { return m_receivedData; }
    AbstractInfoStorage* getStorage() const { return m_storage; }
    void readFlashAddr(uint8_t cmd, uint8_t lng, uint8_t addr, int byteCount);
    void waitForAnswer(int timeoutMs = 500);

public slots:
    bool autoSearchComPorts() override;
    void manualPortConnect() override;
    void closeSerialPort() override;
    void initComPort() override;

    void writeDateTime() override;
    void writeControlRange() override;
    void writeAcceptableViolationTime() override;
    void writeMeasureInterval() override;
    void writeStartDelay() override;
    void writeAllSettings() override;

    void readMeasureInterval() override;
    void readStartDelay() override;
    void readDateTimeFromDevice() override;
    void readFirmwareVersion() override;
    void readLogs() override;
    void readControlRange();
    void readTimezone();
    void readInspections();

private slots:
    // void readInspectionsSize();

    bool identifyDevice() override;
    void updateAllData() override;


private slots:
    void readSerialNumber() override;
    void handleReadyRead();
    void handlePortError(QSerialPort::SerialPortError error);

private:
    void sendCommand(const QByteArray &command);
    QByteArray sendCommandAndWait(const QByteArray &command,
                                  int interPacketTimeoutMs = 100,
                                  int globalTimeoutMs = 20000);
    void delay(int milliseconds);
    void updateDeviceInfo();

    QSerialPort *m_serialPort = nullptr;  // ← инициализируем nullptr
    std::unique_ptr<AbstractSerialProtocol> m_protocol;
    AbstractInfoStorage *m_storage = nullptr;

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
    void logsReadFinished();
    void timezoneReadFinished();
    void inspectionsReadFinished();
    void startDelayReadFinished();
    void intervalReadFinished();
    void dataReady();
};
#endif