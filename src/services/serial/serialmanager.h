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

    // Bridge: установка протокола
    void setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol);
    AbstractSerialProtocol* protocol() const { return m_protocol.get(); }
    QString protocolType() const;

    // AbstractSerialManager interface
    bool isConnected() const override { return m_serialPort->isOpen(); }
    QString portName() const override { return m_serialPort->portName(); }
    uint8_t portNumber() const override;

    // Доступ к serialPort для протоколов
    QSerialPort* serialPort() const { return m_serialPort; }

public slots:
    // Управление подключением
    bool autoSearchComPorts() override;
    void manualPortConnect() override;
    void closeSerialPort() override;

    // Запись настроек
    void writeDateTime() override;
    void writeControlRange() override;
    void writeAcceptableViolationTime() override;
    void writeMeasureInterval() override;
    void writeStartDelay() override;
    void writeAllSettings() override;

    // Чтение настроек
    void readMeasureInterval() override;
    void readStartDelay() override;
    void readDateTimeFromDevice() override;
    void readFirmwareVersion() override;
    void readLogs() override;

    // Идентификация и обновление
    bool identifyDevice() override;
    void updateAllData() override;

private slots:
    void readSerialNumber() override;
    void handleReadyRead();
    void handlePortError(QSerialPort::SerialPortError error);

private:
    void initComPort() override;
    void sendCommand(const QByteArray &command);
    QByteArray sendCommandAndWait(const QByteArray &command,
                                  int interPacketTimeoutMs = 100,
                                  int globalTimeoutMs = 20000);
    void delay(int milliseconds);

    // Приватные утилиты
    void updateDeviceInfo();

    QSerialPort *m_serialPort = nullptr;
    std::unique_ptr<AbstractSerialProtocol> m_protocol;
    AbstractInfoStorage *m_storage = nullptr;

    QByteArray m_receivedData;
    QByteArray m_responseBuffer;
    uint8_t m_repeatTimes = 0;
    bool m_dataDownloaded = false;
    bool m_waitingForResponse = false;
    bool m_responseReady = false;

    // Таймеры для контроля потока данных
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
};

#endif // SERIALMANAGER_H