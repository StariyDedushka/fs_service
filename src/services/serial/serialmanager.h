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
#include <map>
#include "abstractserialprotocol.h"
#include "serialtransport.h"
#include "serialconnectionmanager.h"
#include "logging.h"

class SerialManager : public QObject
{
    Q_OBJECT

public:
    explicit SerialManager(QObject *parent = nullptr);
    ~SerialManager() override;

    void setProtocol(std::unique_ptr<AbstractSerialProtocol> protocol);
    AbstractSerialProtocol* protocol() const { return m_protocol.get(); }
    QString type() const;
    uint8_t portNumber() const;
    void clear() { m_transport->clear(); }
    void flush() { m_transport->flush(); }
    void setPortOpen(const QString& port);

    void initComPort();
    bool autoSearchComPorts();
    void manualPortConnect();
    void closeSerialPort();
    bool isConnected() const { return m_transport && m_transport->isOpen(); }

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

    // Write slots now take the values to write as parameters instead of pulling them
    // from a shared storage object — the caller (SerialProtocolDispatcher) captures its
    // own cached values by copy on the main thread and delivers them through the
    // existing QMetaObject::invokeMethod(..., Qt::QueuedConnection) pattern, so there is
    // no direct cross-thread read from the worker side. See
    // docs/claude/serial-architecture-after.md.
    void writeDateTime(const QDateTime &dateTime);
    void writeControlRange(const QMap<Sensors::ReadingType, std::pair<int, int>> &ranges);
    void writeMeasureInterval(int minutes);
    void writeStartDelay(int minutes);
    void writeInspectionDate();
    void writeAllSettings(const QDateTime &dateTime,
                           const QMap<Sensors::ReadingType, std::pair<int, int>> &ranges,
                           int measureInterval, int startDelay);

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
    void dateTimeReadFinished(const QDateTime &dateTime);
    void firmwareVersionReadFinished(const QString &version);
    void serialNumberReadFinished(const QString &sn);
    void timezoneReadFinished(int shift);
    void intervalReadFinished(int minutes);
    void startDelayReadFinished(int minutes);
    void inspectionDatesReadFinished(const QVector<Data::Inspection> &inspections);
    void controlRangeReadFinished(Sensors::ReadingType type, int lower, int upper);
    void allControlRangesReadFinished();
    void settingsWriteFinished();
    void deviceStateRead(Device::DeviceState state, Device::DeviceState prevState);
    void measurementRead(Sensors::ReadingType type, float value);

private slots:
    void setupPollTimer();
    void stopPollTimer();

private:
    bool pollPorts();
    void dumpLogsRaw(const QByteArray& raw);
    void delay(int milliseconds);

    SerialTransport *m_transport = nullptr;
    // Owns the "find/open/close a physical connection" + baud-rate-juggling logic —
    // split out because that cluster of methods was bulking out this class alongside
    // its actual read/write responsibilities. No signals of its own; this class still
    // emits deviceFound/disconnected/failedToConnect/deviceStateRead itself, so nothing
    // outside SerialManager (SerialProtocolDispatcher, DeviceStatus) had to change. See
    // docs/claude/serial-architecture-after.md.
    std::unique_ptr<SerialConnectionManager> m_connection;

    std::unique_ptr<AbstractSerialProtocol> m_protocol;
    QTimer *m_pollTimer = nullptr;

    // Local "last known" copies, replacing what used to be pulled synchronously from
    // UnifiedInfoStorage mid-read (measureInterval is needed for the log-gap-detection
    // heuristic in readLogs(); logStartTime is needed as the reference point for
    // parseInspectionDateTime()). Updated only by this class's own read slots — no
    // cross-thread access, same staleness characteristics as before (both are already
    // "last successfully read" values, not live device state).
    int m_measureInterval = 1;
    long m_lastLogStartTime = 0;
};

#endif // SERIALMANAGER_H
