// sdmanager.h
#ifndef SDMANAGER_H
#define SDMANAGER_H

#include <QObject>
#include <QtQml/QtQml>
#include <memory>
#include "data_structures.h"

class QThread;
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
 */
class SDManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit SDManager(QObject *parent = nullptr);
    ~SDManager() override;

    Q_INVOKABLE static bool supportsSdCard(const QString &modelType);

    // Pure filesystem discovery (mounted-volume + filename lookup), no device-data
    // interpretation — safe to keep even though the byte-format parsing around it was
    // rewritten from scratch. Returns an empty string if nothing is found.
    Q_INVOKABLE QString findDefaultDataFile() const;

public slots:
    void readFile(const QString &filePath, const QString &modelType);

signals:
    void started();
    void finished();
    void logDataReady(const ProcessedLogBatch &data);
    void error(const QString &message);

private slots:
    void onExtracted(const QByteArray &headerSectorPayload, const QByteArray &blockStream,
                     int unknownBlockCount);
    void onWorkerError(const QString &message);

private:
    std::unique_ptr<AbstractSerialProtocol> createProtocol(const QString &modelType) const;

    QThread *m_thread = nullptr;
    SDReaderWorker *m_worker = nullptr;
    QString m_pendingModelType;
    QString m_sdVolumeName = QStringLiteral("FARMSIBSD");
};

#endif // SDMANAGER_H
