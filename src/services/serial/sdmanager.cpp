// sdmanager.cpp
#include "sdmanager.h"
#include "sdreaderworker.h"
#include "sdtimestampresolver.h"
#include "abstractserialprotocol.h"
#include "protocol102.h"
#include "protocol212.h"
#include "logging.h"
#include <QThread>
#include <QTimer>
#include <QDir>
#include <QStorageInfo>
#include <QMap>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#include <winioctl.h>
#elif defined(Q_OS_LINUX)
#include <QProcess>
#endif

SDManager::SDManager(QObject *parent)
    : QObject(parent)
{
    m_thread = new QThread(this);
    m_worker = new SDReaderWorker();
    m_worker->moveToThread(m_thread);

    connect(m_worker, &SDReaderWorker::extracted, this, &SDManager::onExtracted, Qt::QueuedConnection);
    connect(m_worker, &SDReaderWorker::error, this, &SDManager::onWorkerError, Qt::QueuedConnection);

    m_thread->start();

    // Card presence is polled independently of any device connection — QStorageInfo is
    // a lightweight local OS query, cheap enough to poll every couple of seconds
    // directly on the main thread without needing the worker thread involved at all.
    m_presenceTimer = new QTimer(this);
    m_presenceTimer->setInterval(2000);
    connect(m_presenceTimer, &QTimer::timeout, this, &SDManager::checkCardPresence);
    m_presenceTimer->start();
    checkCardPresence(); // don't wait for the first tick for the initial state
}

SDManager::~SDManager()
{
    // Matches ApplicationContext's own cleanup of SerialManager: stop the thread's
    // event loop first, then delete the parentless worker explicitly once it's
    // guaranteed idle, rather than relying on deleteLater()+QThread::finished.
    m_thread->quit();
    m_thread->wait();
    delete m_worker;
}

bool SDManager::supportsSdCard(const QString &modelType)
{
    return modelType == QStringLiteral("102") || modelType == QStringLiteral("212");
}

std::unique_ptr<AbstractSerialProtocol> SDManager::createProtocol(const QString &modelType) const
{
    if (modelType == QStringLiteral("102"))
        return std::make_unique<Protocol102>();
    if (modelType == QStringLiteral("212"))
        return std::make_unique<Protocol212>();
    return nullptr;
}

void SDManager::readFile(const QString &filePath, const QString &modelType)
{
    if (!supportsSdCard(modelType)) {
        emit error(QStringLiteral("Model '%1' does not support SD card reading").arg(modelType));
        return;
    }

    m_pendingModelType = modelType;
    emit started();
    m_readTimer.start();

    QMetaObject::invokeMethod(m_worker, [this, filePath]() {
        m_worker->readFile(filePath);
    }, Qt::QueuedConnection);
}

void SDManager::onExtracted(qint64 fileSizeBytes, const QByteArray &headerSectorPayload,
                            const QByteArray &blockStream, int unknownBlockCount)
{
    Q_UNUSED(headerSectorPayload); // see the class doc comment in sdtimestampresolver.h —
                                    // this was wrongly assumed to carry parseLogs()'s
                                    // header; it isn't used for timing anymore.
    if (unknownBlockCount > 0) {
        Logger::logInfo(QString("SD extraction: %1 unclassified block(s) encountered")
                             .arg(unknownBlockCount));
    }

    auto protocol = createProtocol(m_pendingModelType);
    if (!protocol) {
        emit error(QStringLiteral("Unsupported model for SD parsing: %1").arg(m_pendingModelType));
        emit finished();
        return;
    }

    // interval is unused by Protocol102/Protocol212's parseLogs() (confirmed via their
    // own Q_UNUSED(interval)) — passing 1 to match SerialManager's own default. This
    // gives correct temperature/humidity values (confirmed bit-identical to the
    // reference decoder) but WRONG timestamps — parseLogs() assumes a single
    // serial-style header, which SD data doesn't have. Timestamps are recomputed below
    // and overwrite parseLogs()'s own.
    ProcessedLogBatch batch = protocol->parseLogs(blockStream, 1);

    if (batch.isEmpty()) {
        emit error(QStringLiteral("SD data parsed to zero log points"));
        emit finished();
        return;
    }

    // SdTimestampResolver walks the exact same blockStream and produces one entry per
    // DataPoint block, in the same order parseLogs() emits its own DataPoint-only
    // output for that buffer — see sdtimestampresolver.h for why they line up. Points
    // with no ServicePoint anchor yet (before the first one in the file) are dropped —
    // there's no way to know their real time, and a wrong-but-plausible guess would be
    // worse than omitting them.
    SdTimestampResolver::Result resolveResult = SdTimestampResolver::resolve(blockStream);
    const QVector<SdTimestampResolver::Resolved> &resolved = resolveResult.dataPoints;

    // --- Temporary diagnostics: not a fix, just visibility into what the resolver
    // actually found, to distinguish "byte-misalignment produces scattered garbage
    // anchors" from "genuine old/stale data still present on the card" from something
    // else entirely. Remove once the real cause is confirmed. ---
    {
        const auto &anchors = resolveResult.serviceAnchors;
        int backwardJumps = 0;
        for (int i = 1; i < anchors.size(); ++i) {
            if (anchors[i].epochSeconds < anchors[i - 1].epochSeconds)
                ++backwardJumps;
        }
        QMap<QDate, int> perDay;
        for (const auto &a : anchors)
            perDay[QDateTime::fromSecsSinceEpoch(a.epochSeconds).date()]++;

        Logger::logInfo(QString("SD diag: %1 block(s) total, %2 ServicePoint anchor(s), "
                                "%3 DataPoint block(s), %4 distinct calendar date(s) among "
                                "anchors, %5/%6 anchor-to-anchor transitions go backward in time")
                             .arg(blockStream.size() / 6)
                             .arg(anchors.size())
                             .arg(resolved.size())
                             .arg(perDay.size())
                             .arg(backwardJumps)
                             .arg(qMax(0, anchors.size() - 1)));

        for (auto it = perDay.constBegin(); it != perDay.constEnd(); ++it) {
            Logger::logInfo(QString("SD diag: date %1 — %2 anchor(s)")
                                 .arg(it.key().toString("dd.MM.yyyy"))
                                 .arg(it.value()));
        }

        int logCount = qMin(anchors.size(), 20);
        for (int i = 0; i < logCount; ++i) {
            Logger::logInfo(QString("SD diag: anchor[block %1] = %2")
                                 .arg(anchors[i].blockIndex)
                                 .arg(QDateTime::fromSecsSinceEpoch(anchors[i].epochSeconds)
                                          .toString("dd.MM.yyyy HH:mm")));
        }
        if (anchors.size() > logCount) {
            Logger::logInfo(QString("SD diag: ... %1 more anchor(s) ...").arg(anchors.size() - logCount));
        }
    }
    // --- end diagnostics ---

    ProcessedLogBatch corrected;
    corrected.reserve(batch.size());
    for (int k = 0; k < batch.size() && k < resolved.size(); ++k) {
        if (!resolved[k].valid)
            continue;
        Data::LogPoint point = batch[k];
        point.timestamp = static_cast<quint64>(resolved[k].epochSeconds);
        corrected.append(point);
    }
    batch = corrected;

    if (batch.isEmpty()) {
        emit error(QStringLiteral("SD data contained no timestamped points (no ServicePoint "
                                  "anchor found before any DataPoint)"));
        emit finished();
        return;
    }

    // SD data's ServicePoint-anchored timing isn't guaranteed monotonic in FILE order —
    // confirmed against real data: SD storage can hold several old/leftover sessions
    // (previous deployments/tests) in non-chronological byte order, e.g. reused fixed
    // slots. LogRepository/the chart assume chronological order (it's what a single
    // continuous serial read always produces), so this is sorted into that order here.
    std::sort(batch.begin(), batch.end(), [](const Data::LogPoint &a, const Data::LogPoint &b) {
        return a.timestamp < b.timestamp;
    });

    // Split into every contiguous recording session on the card — confirmed against
    // real data: SD storage can hold several old/leftover sessions (previous
    // deployments/tests). Boundary: a forward scan collecting every gap over 6 hours
    // (comfortably bigger than any measurement interval this device supports,
    // comfortably smaller than the multi-day-plus gaps confirmed between real
    // leftover sessions) as a new session's start. Previously this only kept the
    // single most recent session and discarded the rest outright; now every session
    // is kept and exposed via detectedSessions()/selectSession() so the user can pick
    // which recorded period to load into the chart/table/report.
    constexpr qint64 SessionGapThresholdSecs = 6 * 3600;
    QVector<Session> sessions;
    int segmentStart = 0;
    for (int i = 1; i < batch.size(); ++i) {
        qint64 gap = static_cast<qint64>(batch[i].timestamp) - static_cast<qint64>(batch[i - 1].timestamp);
        if (gap > SessionGapThresholdSecs) {
            sessions.append({segmentStart, i - 1});
            segmentStart = i;
        }
    }
    sessions.append({segmentStart, static_cast<int>(batch.size()) - 1});

    QStringList labels;
    labels.reserve(sessions.size());
    for (const Session &s : sessions) {
        const QDateTime start = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(batch[s.startIndex].timestamp));
        const QDateTime end = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(batch[s.endIndex].timestamp));
        labels << QString("%1 - %2").arg(start.toString("dd.MM.yyyy HH:mm"), end.toString("dd.MM.yyyy HH:mm"));
    }

    if (sessions.size() > 1) {
        Logger::logInfo(QString("SD: detected %1 recording session(s) on the card").arg(sessions.size()));
    }

    m_fullBatch = batch;
    m_sessions = sessions;
    m_sessionLabels = labels;

    m_lastFileSize = fileSizeBytes;
    m_lastReadDurationMs = m_readTimer.elapsed();

    // Default to the newest session -- matches this feature's previous behavior
    // (only the latest session was ever shown) as the starting point; the user can
    // switch to an older one afterward via selectSession() without re-reading the
    // card.
    selectSession(m_sessions.size() - 1);
    emit finished();
}

void SDManager::selectSession(int index)
{
    if (index < 0 || index >= m_sessions.size()) {
        Logger::logWarning(QString("SDManager::selectSession: index %1 out of range (0..%2)")
                                .arg(index).arg(m_sessions.size() - 1));
        return;
    }

    m_selectedSessionIndex = index;
    const Session &s = m_sessions.at(index);
    ProcessedLogBatch selected(m_fullBatch.begin() + s.startIndex, m_fullBatch.begin() + s.endIndex + 1);

    const qint64 minTs = static_cast<qint64>(selected.first().timestamp);
    const qint64 maxTs = static_cast<qint64>(selected.last().timestamp);

    m_lastEntryCount = selected.size();
    m_lastPeriodStart = QDateTime::fromSecsSinceEpoch(minTs);
    m_lastPeriodEnd = QDateTime::fromSecsSinceEpoch(maxTs);
    emit statisticsChanged();

    emit logDataReady(selected);
}

void SDManager::onWorkerError(const QString &message)
{
    Logger::logError(QString("SD read error: %1").arg(message));
    emit error(message);
    emit finished();
}

void SDManager::checkCardPresence()
{
    bool present = false;
    QString filePath;
    QString rootPath;

    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo &volume : volumes) {
        if (volume.isValid() && volume.isReady() && volume.name() == m_sdVolumeName) {
            present = true;
            rootPath = volume.rootPath();
            QDir dir(rootPath);
            for (const QString &file : dir.entryList(QDir::Files)) {
                if (file.contains(QStringLiteral("TH_Data.bin"))) {
                    filePath = dir.absoluteFilePath(file);
                    break;
                }
            }
            break;
        }
    }

    if (present != m_cardPresent || filePath != m_cardFilePath) {
        m_cardPresent = present;
        m_cardFilePath = filePath;
        m_cardRootPath = rootPath;
        emit cardPresenceChanged();
    }
}

bool SDManager::ejectCard()
{
    if (m_cardRootPath.isEmpty()) {
        Logger::logWarning("SDManager::ejectCard: no card currently present");
        return false;
    }

#ifdef Q_OS_WIN
    // rootPath is like "D:/" -- CreateFileW/DeviceIoControl need "\\.\D:". Standard
    // lock -> dismount -> allow-removal -> eject sequence. NOT VERIFIED against real
    // Windows hardware -- no Windows machine available in this development
    // environment; confirm in the field before relying on this.
    const QString driveLetter = m_cardRootPath.left(2); // e.g. "D:"
    const QString devicePath = QStringLiteral("\\\\.\\") + driveLetter;
    HANDLE hDevice = CreateFileW(
        reinterpret_cast<const wchar_t *>(devicePath.utf16()),
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, 0, nullptr);
    if (hDevice == INVALID_HANDLE_VALUE) {
        Logger::logError("SDManager::ejectCard: could not open device handle for " + devicePath);
        return false;
    }

    DWORD bytesReturned = 0;
    BOOL ok = TRUE;
    ok = DeviceIoControl(hDevice, FSCTL_LOCK_VOLUME, nullptr, 0, nullptr, 0, &bytesReturned, nullptr) && ok;
    ok = DeviceIoControl(hDevice, FSCTL_DISMOUNT_VOLUME, nullptr, 0, nullptr, 0, &bytesReturned, nullptr) && ok;

    PREVENT_MEDIA_REMOVAL pmr{};
    pmr.PreventMediaRemoval = FALSE;
    DeviceIoControl(hDevice, IOCTL_STORAGE_MEDIA_REMOVAL, &pmr, sizeof(pmr), nullptr, 0, &bytesReturned, nullptr);

    ok = DeviceIoControl(hDevice, IOCTL_STORAGE_EJECT_MEDIA, nullptr, 0, nullptr, 0, &bytesReturned, nullptr) && ok;

    CloseHandle(hDevice);
    if (!ok) {
        Logger::logError("SDManager::ejectCard: eject sequence failed for " + devicePath);
        return false;
    }
    Logger::logInfo("SDManager::ejectCard: ejected " + m_cardRootPath);
    return true;
#elif defined(Q_OS_LINUX)
    // `eject` handles unmount + physical eject for removable USB storage in one
    // step, and is present on essentially every desktop Linux install -- avoids
    // adding a udisks2/D-Bus dependency this project doesn't otherwise have.
    QString mountPoint = m_cardRootPath;
    if (mountPoint.endsWith('/'))
        mountPoint.chop(1);
    const int exitCode = QProcess::execute(QStringLiteral("eject"), {mountPoint});
    if (exitCode != 0) {
        Logger::logError(QString("SDManager::ejectCard: 'eject %1' failed (exit code %2)")
                              .arg(mountPoint).arg(exitCode));
        return false;
    }
    Logger::logInfo("SDManager::ejectCard: ejected " + mountPoint);
    return true;
#else
    Logger::logWarning("SDManager::ejectCard: not implemented on this platform");
    return false;
#endif
}
