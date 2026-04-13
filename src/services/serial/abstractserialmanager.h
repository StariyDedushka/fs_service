// abstractserialmanager.h
#ifndef ABSTRACTSERIALMANAGER_H
#define ABSTRACTSERIALMANAGER_H

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>
#include "data_structures.h"

/**
 * @brief Абстрактный менеджер последовательного порта
 *
 * Определяет интерфейс для управления последовательным подключением
 * и высокоуровневыми операциями с устройством.
 */
class AbstractSerialManager : public QObject
{
    Q_OBJECT
    QML_INTERFACE
    QML_UNCREATABLE("This is an interface for serial managers")

public:
    explicit AbstractSerialManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AbstractSerialManager() = default;

    // Состояние подключения
    virtual bool isConnected() const = 0;
    virtual QString portName() const = 0;
    virtual uint8_t portNumber() const = 0;

public slots:
    // Управление подключением
    virtual bool autoSearchComPorts() = 0;
    virtual void manualPortConnect() = 0;
    virtual void closeSerialPort() = 0;

    // Запись настроек на устройство
    virtual void writeDateTime() = 0;
    virtual void writeControlRange() = 0;
    virtual void writeAcceptableViolationTime() = 0;
    virtual void writeMeasureInterval() = 0;
    virtual void writeStartDelay() = 0;
    virtual void writeAllSettings() = 0;

    // Чтение настроек с устройства
    virtual void readMeasureInterval() = 0;
    virtual void readStartDelay() = 0;
    virtual void readDateTimeFromDevice() = 0;
    virtual void readFirmwareVersion() = 0;
    virtual void readLogs() = 0;

    // Идентификация и обновление данных
    virtual bool identifyDevice() = 0;
    virtual void updateAllData() = 0;

protected slots:
    virtual void readSerialNumber() = 0;

signals:
    // Сигналы подключения
    void deviceFound(const QString &name);
    void deviceDisconnected(const QString &name);
    void connected();
    void failedToConnect();

    // Сигналы завершения операций чтения
    void readingFinished();
    void logsReadStarted();
    void logsReadFinished();
    void timezoneReadFinished();
    void inspectionsReadFinished();
    void startDelayReadFinished();
    void intervalReadFinished();

    // Сигналы с данными
    void snReadFinished(const QString &serialNumber);
    void fwVersionReadFinished(const QString &firmwareVersion);
    void verificationDateRecorded();
    void controlRangeReadFinished(const QString &field, int min, int max);
    void logDataReady(const QVector<Data::LogPoint> &data);

protected:
    virtual void initComPort() = 0;
};

#endif // ABSTRACTSERIALMANAGER_H