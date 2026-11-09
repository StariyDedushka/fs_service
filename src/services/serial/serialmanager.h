// serialmanager.h
#ifndef SERIALMANAGER_H
#define SERIALMANAGER_H

#include <QObject>
#include <QStringList>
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
    // Scans every available port once, trying every registered protocol's handshake
    // against each port that actually opens, instead of the old approach of scanning
    // every port once per protocol (three full passes over the same port list,
    // including every port that fails to even open -- see docs/claude/task-state.md
    // for the measured cost of that on a machine with many phantom serial devices).
    // Falls back to a one-shot baud-mismatch recovery attempt (matching
    // tryRecoverFromSpeedConflict()'s existing approach) only for a port that
    // actually returned *some* response but didn't match any protocol -- not for
    // ports that stayed silent, which covers the overwhelming majority of ports on
    // a typical scan and would otherwise make every failed port cost a full
    // recovery-dance's worth of extra round trips.
    bool autoSearchAllProtocols(const QMap<QString, std::function<std::unique_ptr<AbstractSerialProtocol>()>> &factories);
    void manualPortConnect();
    void closeSerialPort();
    bool isConnected() const { return m_transport && m_transport->isOpen(); }

    QByteArray requestData(const QByteArray &command,
                           int interPacketTimeoutMs = 50,
                           int globalTimeoutMs = 500);
    QList<QByteArray> splitCommands(const QByteArray& commands);
    // virtual so tests can override it to record commands instead of forwarding to
    // a real SerialTransport -- no existing override anywhere, so this is a
    // zero-behavior-change addition for production code. See
    // tests/serial/test_protocol102_eeprom.cpp / docs/claude/eeprom-102-testing.md.
    virtual void sendCommands(const QByteArray &commands);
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
    // Read-only factory verification (поверка) date: flag at 0x4D + BCD date at
    // 0x12..0x15, matching the reference tool. Emits an invalid QDate when the flag
    // says "not set" (or the protocol doesn't support it).
    void readVerificationDate();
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

    // Generic send-read-compare verification: re-reads (synchronously, via the same
    // requestData() this class already uses for every other read) each field
    // writeAllSettings() just wrote and compares it against what was requested.
    // Returns the names of fields that failed to verify (empty = everything
    // verified). Only checks fields the current protocol actually supports writing
    // (same per-field capability guards writeControlRange()/writeMeasureInterval()/
    // writeStartDelay() already use), so an unsupported field is neither written nor
    // verified. Deliberately does NOT verify the inspection date/time: Protocol*::
    // parseInspectionDateTime() has a separate, pre-existing bug (unrelated to this
    // change) that makes its output unreliable for comparison -- see
    // docs/customer-corrections-observations.md. It is still written, just not
    // verified.
    QStringList verifySettingsWrite(const QDateTime &dateTime,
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
    // Distinct from logsReadFinished(): fired instead of it when the device returned
    // no log data at all, so QML can tell a genuine completion from a failed read
    // rather than treating both the same way.
    void logsReadFailed();
    void logDataReady(const ProcessedLogBatch& data);
    void dateTimeReadFinished(const QDateTime &dateTime);
    void firmwareVersionReadFinished(const QString &version);
    void serialNumberReadFinished(const QString &sn);
    void timezoneReadFinished(int shift);
    void intervalReadFinished(int minutes);
    void startDelayReadFinished(int minutes);
    void inspectionDatesReadFinished(const QVector<Data::Inspection> &inspections);
    void verificationDateReadFinished(const QDate &date);
    void controlRangeReadFinished(Sensors::ReadingType type, int lower, int upper);
    void allControlRangesReadFinished();
    // success is false if verifySettingsWrite() found any mismatch between what was
    // sent and what the device reports back; failedFields names which ones (see
    // verifySettingsWrite()'s own doc comment for exactly what is/isn't checked).
    void settingsWriteFinished(bool success, const QStringList &failedFields);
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
    // qint64, not long -- holds a Unix epoch-seconds value; long is 32-bit on
    // Windows. See docs/claude/windows-epoch-forensics.md.
    qint64 m_lastLogStartTime = 0;
};

#endif // SERIALMANAGER_H
