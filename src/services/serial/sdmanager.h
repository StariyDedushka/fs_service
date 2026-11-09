// sdmanager.h
#ifndef SDMANAGER_H
#define SDMANAGER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QDateTime>
#include <QElapsedTimer>
#include <QStringList>
#include <map>
#include <memory>
#include "data_structures.h"
#include "sdblockheader.h"

class QThread;
class QTimer;
class SDReaderWorker;
class AbstractSerialProtocol;

/**
 * @brief Main-thread-facing entry point for reading device logs from an SD card file.
 *
 * Mirrors SerialProtocolDispatcher's role for the serial path: the safe, QML-facing
 * gateway that marshals a read request to a worker thread (SDReaderWorker) and, once
 * the raw blocks come back, hands them to the SAME AbstractSerialProtocol::parseLogs()
 * the serial path already uses — so SD-sourced data reaches the app as an ordinary
 * ProcessedLogBatch via logDataReady(), exactly like SerialManager's own signal.
 * ApplicationContext wires this to LogRepository the same way.
 *
 * Deliberately separate from SerialManager/SerialProtocolDispatcher: SD reading is a
 * single synchronous local-file operation, structurally nothing like a multi-command
 * serial exchange with timeouts, so sharing an abstraction with SerialTransport would
 * force an awkward fit for no benefit. The only reuse point that actually makes sense —
 * parseLogs() — is already reusable as-is, since it just takes a QByteArray + interval
 * and doesn't care where the bytes came from.
 *
 * SD support is optional: only Protocol102/Protocol212 declare
 * AbstractSerialProtocol::supportsSdCard() true. Nothing else in the app depends on
 * this class existing.
 *
 * Deliberately independent of the currently connected device — the card can be read
 * with no device present at all, so the caller (SDCardPage.qml) supplies the model
 * type explicitly instead of this class ever consulting DeviceStatus.
 */
class SDManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Statistics from the most recently successful read — updated together right
    // before logDataReady() fires, so QML can bind to them once it sees that signal
    // (or just read them any time; they hold the last successful read's values).
    Q_PROPERTY(qint64 lastFileSize READ lastFileSize NOTIFY statisticsChanged)
    Q_PROPERTY(qint64 lastReadDurationMs READ lastReadDurationMs NOTIFY statisticsChanged)
    Q_PROPERTY(int lastEntryCount READ lastEntryCount NOTIFY statisticsChanged)
    Q_PROPERTY(QDateTime lastPeriodStart READ lastPeriodStart NOTIFY statisticsChanged)
    Q_PROPERTY(QDateTime lastPeriodEnd READ lastPeriodEnd NOTIFY statisticsChanged)

    // One display label per detected recording session on the card (see
    // onExtracted()'s session-boundary scan), "dd.MM.yyyy HH:mm - dd.MM.yyyy HH:mm",
    // oldest first -- for SDCardPage.qml's session ComboBox. selectedSessionIndex is
    // the index selectSession() last applied (defaults to the newest session, index
    // count-1, right after a read -- matches this feature's previous "keep only the
    // latest session" behavior as the default).
    Q_PROPERTY(QStringList detectedSessions READ detectedSessions NOTIFY statisticsChanged)
    Q_PROPERTY(int selectedSessionIndex READ selectedSessionIndex NOTIFY statisticsChanged)

    // Devices found on the card. Unlike the old assumption ("the SD format carries no
    // model/serial"), every data block's 512-byte header DOES carry the model ("102"/
    // "212") and the six-digit serial, plus the block's first/last data time -- that is
    // how the customer's reference tool labels blocks. A single card can contain data
    // from several devices, so the UI lists them and the selected one drives both the
    // parse protocol and the report template/name.
    Q_PROPERTY(QStringList detectedDevices READ detectedDevices NOTIFY statisticsChanged)
    Q_PROPERTY(int selectedDeviceIndex READ selectedDeviceIndex NOTIFY statisticsChanged)
    Q_PROPERTY(QString selectedDeviceModel READ selectedDeviceModel NOTIFY statisticsChanged)
    Q_PROPERTY(QString selectedDeviceSerial READ selectedDeviceSerial NOTIFY statisticsChanged)
    Q_PROPERTY(QString selectedDeviceNextCalibrationDate READ selectedDeviceNextCalibrationDate
                   NOTIFY statisticsChanged)

    // Reactive card presence — polled independently of any device connection, so the
    // UI can enable reading the moment a FARMSIBSD-named volume shows up, whether or
    // not a device is connected or even in the room. cardPresent reflects the volume
    // alone; cardFilePath is only non-empty once a matching data file is also found on
    // it (the read button should gate on the latter).
    Q_PROPERTY(bool cardPresent READ cardPresent NOTIFY cardPresenceChanged)
    Q_PROPERTY(QString cardVolumeName READ cardVolumeName CONSTANT)
    Q_PROPERTY(QString cardFilePath READ cardFilePath NOTIFY cardPresenceChanged)

public:
    explicit SDManager(QObject *parent = nullptr);
    ~SDManager() override;

    Q_INVOKABLE static bool supportsSdCard(const QString &modelType);
    // Safely unmounts/ejects the currently detected card (no-op, returns false, if no
    // card is present). NOT VERIFIED on real Windows hardware -- no Windows machine
    // available in this development environment; the eject sequence follows the
    // standard, well-documented Win32 API pattern (lock -> dismount -> allow removal
    // -> eject), but should be confirmed in the field before being relied on.
    Q_INVOKABLE bool ejectCard();

    qint64 lastFileSize() const { return m_lastFileSize; }
    qint64 lastReadDurationMs() const { return m_lastReadDurationMs; }
    int lastEntryCount() const { return m_lastEntryCount; }
    QDateTime lastPeriodStart() const { return m_lastPeriodStart; }
    QDateTime lastPeriodEnd() const { return m_lastPeriodEnd; }
    QStringList detectedSessions() const { return m_sessionLabels; }
    int selectedSessionIndex() const { return m_selectedSessionIndex; }
    QStringList detectedDevices() const { return m_deviceLabels; }
    int selectedDeviceIndex() const { return m_selectedDeviceIndex; }
    QString selectedDeviceModel() const;
    QString selectedDeviceSerial() const;
    QString selectedDeviceNextCalibrationDate() const;
    // Latest control ranges decoded from this device's range ServicePoints (212 only;
    // 102 carries its range inside the data records instead). No entry = not present.
    bool hasControlRange(Sensors::ReadingType type) const;
    int controlRangeLower(Sensors::ReadingType type) const;
    int controlRangeUpper(Sensors::ReadingType type) const;
    // Re-slices the full (uncut, all-sessions) batch from the most recent read down
    // to just the session at `index` (as ordered in detectedSessions()) and re-emits
    // it through logDataReady() -- same downstream path (LogRepository::setLogData())
    // a fresh read already goes through, so switching sessions updates the
    // chart/table/report without re-reading the card. No-op if `index` is out of
    // range or no read has happened yet.
    Q_INVOKABLE void selectSession(int index);
    // Switches to another device found on the card (re-slices its already-parsed data;
    // no re-read). Selects that device's newest session.
    Q_INVOKABLE void selectDevice(int index);
    // The model type passed into the most recent readFile() call — SDManager has no
    // deviceFound-equivalent signal (deliberately independent of any live device), so
    // ApplicationContext reads this back after logDataReady() to wire up the exporter/
    // device-identity the same way the live serial path does off deviceFound.
    // The model of the currently selected device (from its block header). Kept under
    // the old name because ApplicationContext already reads it after logDataReady().
    QString lastModelType() const;

    bool cardPresent() const { return m_cardPresent; }
    QString cardVolumeName() const { return m_sdVolumeName; }
    QString cardFilePath() const { return m_cardFilePath; }

public slots:
    void readFile(const QString &filePath, const QString &modelType);

signals:
    void started();
    void finished();
    void logDataReady(const ProcessedLogBatch &data);
    void error(const QString &message);
    void statisticsChanged();
    void cardPresenceChanged();

private slots:
    void onExtracted(qint64 fileSizeBytes, const QVector<SdDeviceBlock> &blocks,
                     int unknownBlockCount);
    void onWorkerError(const QString &message);
    void checkCardPresence();

private:
    std::unique_ptr<AbstractSerialProtocol> createProtocol(const QString &modelType) const;

    QThread *m_thread = nullptr;
    SDReaderWorker *m_worker = nullptr;
    QString m_pendingModelType;
    QString m_sdVolumeName = QStringLiteral("FARMSIBSD");
    QElapsedTimer m_readTimer;
    QTimer *m_presenceTimer = nullptr;

    bool m_cardPresent = false;
    QString m_cardFilePath;
    QString m_cardRootPath;

    qint64 m_lastFileSize = 0;
    qint64 m_lastReadDurationMs = 0;
    int m_lastEntryCount = 0;
    QDateTime m_lastPeriodStart;
    QDateTime m_lastPeriodEnd;

    // Multi-session detection (see onExtracted()): m_fullBatch holds every point from
    // the most recent read, sorted chronologically but NOT cut down to one session;
    // m_sessions marks each contiguous run's [start, end] index range within it.
    // selectSession() slices from m_fullBatch, never re-reads the card.
    struct Session { int startIndex; int endIndex; };

    // One physical device found on the card (unique model + serial), with all of its
    // blocks merged chronologically and split into recording sessions.
    struct DeviceEntry {
        SdBlockHeader header;              // identity/date from its first block
        ProcessedLogBatch fullBatch;       // all blocks of this device, sorted by time
        QVector<Session> sessions;
        QStringList sessionLabels;
        std::map<Sensors::ReadingType, std::pair<int, int>> ranges;
    };

    ProcessedLogBatch m_fullBatch;
    QVector<Session> m_sessions;
    QStringList m_sessionLabels;
    int m_selectedSessionIndex = -1;

    QVector<DeviceEntry> m_devices;
    QStringList m_deviceLabels;
    int m_selectedDeviceIndex = -1;
};

#endif // SDMANAGER_H
