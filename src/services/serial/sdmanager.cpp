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
    // SdDeviceBlock/QVector<SdDeviceBlock> cross a queued signal from the reader
    // thread, so they must be registered before the worker emits.
    qRegisterMetaType<SdDeviceBlock>("SdDeviceBlock");
    qRegisterMetaType<QVector<SdDeviceBlock>>("QVector<SdDeviceBlock>");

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

void SDManager::onExtracted(qint64 fileSizeBytes, const QVector<SdDeviceBlock> &blocks,
                            int unknownBlockCount)
{
    if (unknownBlockCount > 0) {
        Logger::logInfo(QString("SD extraction: %1 unclassified block(s) encountered")
                             .arg(unknownBlockCount));
    }

    if (blocks.isEmpty()) {
        emit error(QStringLiteral("SD data file has no device data blocks"));
        emit finished();
        return;
    }

    struct ParsedBlock {
        SdBlockHeader header;
        ProcessedLogBatch batch;
        std::map<Sensors::ReadingType, std::pair<int, int>> ranges;
    };

    // Decode each block with ITS OWN protocol. Blocks are grouped by the header's
    // model+serial, so a card holding both 102 and 212 data is no longer parsed as one
    // merged (and therefore partly wrong/zeroed) stream.
    QVector<ParsedBlock> parsedBlocks;
    for (const SdDeviceBlock &block : blocks) {
        const SdBlockHeader &header = block.header;
        auto protocol = createProtocol(header.model);
        if (!protocol) {
            Logger::logWarning(QString("SD block at sector %1 has unsupported model '%2'")
                                   .arg(header.sector).arg(header.model));
            continue;
        }

        ProcessedLogBatch values = protocol->parseLogs(block.stream, 1);
        if (values.isEmpty())
            continue;

        const SdTimestampResolver::Result resolveResult = SdTimestampResolver::resolve(block.stream);
        const QVector<SdTimestampResolver::Resolved> &resolved = resolveResult.dataPoints;

        ProcessedLogBatch corrected;
        corrected.reserve(values.size());
        for (int k = 0; k < values.size() && k < resolved.size(); ++k) {
            if (!resolved[k].valid)
                continue;
            Data::LogPoint point = values[k];
            point.timestamp = static_cast<quint64>(resolved[k].epochSeconds);
            corrected.append(point);
        }
        if (corrected.isEmpty())
            continue;
        std::sort(corrected.begin(), corrected.end(), [](const Data::LogPoint &a, const Data::LogPoint &b) {
            return a.timestamp < b.timestamp;
        });

        ParsedBlock parsed;
        parsed.header = header;
        parsed.batch = corrected;

        // 212 stores control ranges in $40/$50 ServicePoints inside the block
        // (reference: ranges211Unpackage()). Latest record wins; 102 keeps its range
        // inside the data records and is not handled here.
        for (int off = 0; off + 6 <= block.stream.size(); off += 6) {
            const auto *record = reinterpret_cast<const quint8 *>(block.stream.constData() + off);
            const int nibble = record[0] >> 4;
            if (nibble != 0x4 && nibble != 0x5)
                continue;
            const int intMin = static_cast<qint8>(record[2]);
            const int intMax = static_cast<qint8>(record[3]);
            const int extMin = static_cast<qint8>(record[4]);
            const int extMax = static_cast<qint8>(record[5]);
            if (nibble == 0x4) {
                parsed.ranges[Sensors::TemperatureIn] = {intMin, intMax};
                parsed.ranges[Sensors::TemperatureOut] = {extMin, extMax};
            } else {
                parsed.ranges[Sensors::HumidityIn] = {intMin, intMax};
                parsed.ranges[Sensors::HumidityOut] = {extMin, extMax};
            }
        }

        Logger::logInfo(QString("SD block: %1, sector %2, %3 point(s), %4 - %5")
                            .arg(header.displayLabel())
                            .arg(header.sector)
                            .arg(corrected.size())
                            .arg(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(corrected.first().timestamp))
                                     .toString("dd.MM.yyyy HH:mm"),
                                 QDateTime::fromSecsSinceEpoch(static_cast<qint64>(corrected.last().timestamp))
                                     .toString("dd.MM.yyyy HH:mm")));
        parsedBlocks.append(parsed);
    }

    if (parsedBlocks.isEmpty()) {
        emit error(QStringLiteral("SD data parsed to zero log points"));
        emit finished();
        return;
    }

    // Group by device identity from the block headers.
    QVector<DeviceEntry> devices;
    for (const ParsedBlock &parsed : parsedBlocks) {
        int index = -1;
        for (int i = 0; i < devices.size(); ++i) {
            if (devices.at(i).header.model == parsed.header.model
                && devices.at(i).header.serial == parsed.header.serial) {
                index = i;
                break;
            }
        }
        if (index < 0) {
            DeviceEntry entry;
            entry.header = parsed.header;
            devices.append(entry);
            index = devices.size() - 1;
        } else if (!devices.at(index).header.productionDate.isValid()
                   && parsed.header.productionDate.isValid()) {
            // The first block of this device may have an empty THDate (seen on the
            // real 16.08 block); use the first block of the same serial that has one.
            devices[index].header.productionDate = parsed.header.productionDate;
        }
        devices[index].fullBatch += parsed.batch;
        for (const auto &[type, range] : parsed.ranges)
            devices[index].ranges[type] = range;
    }

    // Per device: chronological order + contiguous recording sessions (same >6h gap
    // rule as before, now applied INSIDE one device instead of across all of them).
    constexpr qint64 SessionGapThresholdSecs = 6 * 3600;
    m_deviceLabels.clear();
    for (DeviceEntry &device : devices) {
        std::sort(device.fullBatch.begin(), device.fullBatch.end(),
                  [](const Data::LogPoint &a, const Data::LogPoint &b) {
                      return a.timestamp < b.timestamp;
                  });

        int segmentStart = 0;
        for (int i = 1; i < device.fullBatch.size(); ++i) {
            const qint64 gap = static_cast<qint64>(device.fullBatch[i].timestamp)
                               - static_cast<qint64>(device.fullBatch[i - 1].timestamp);
            if (gap > SessionGapThresholdSecs) {
                device.sessions.append({segmentStart, i - 1});
                segmentStart = i;
            }
        }
        device.sessions.append({segmentStart, static_cast<int>(device.fullBatch.size()) - 1});

        device.sessionLabels.clear();
        for (const Session &s : device.sessions) {
            const QDateTime start = QDateTime::fromSecsSinceEpoch(
                static_cast<qint64>(device.fullBatch.at(s.startIndex).timestamp));
            const QDateTime end = QDateTime::fromSecsSinceEpoch(
                static_cast<qint64>(device.fullBatch.at(s.endIndex).timestamp));
            device.sessionLabels << QString("%1 - %2").arg(start.toString("dd.MM.yyyy HH:mm"),
                                                           end.toString("dd.MM.yyyy HH:mm"));
        }
        m_deviceLabels << device.header.displayLabel();
    }

    if (devices.size() > 1) {
        Logger::logInfo(QString("SD: detected %1 device(s) on the card").arg(devices.size()));
    }

    m_devices = devices;
    m_lastFileSize = fileSizeBytes;
    m_lastReadDurationMs = m_readTimer.elapsed();

    // Default: the device with the newest data (matches the previous "latest session"
    // behavior); the user can switch devices/sessions without re-reading the card.
    int newestDevice = 0;
    qint64 newestTimestamp = -1;
    for (int i = 0; i < m_devices.size(); ++i) {
        const qint64 last = static_cast<qint64>(m_devices.at(i).fullBatch.last().timestamp);
        if (last > newestTimestamp) {
            newestTimestamp = last;
            newestDevice = i;
        }
    }
    selectDevice(newestDevice);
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


void SDManager::selectDevice(int index)
{
    if (index < 0 || index >= m_devices.size()) {
        Logger::logWarning(QString("SDManager::selectDevice: index %1 out of range (0..%2)")
                               .arg(index).arg(m_devices.size() - 1));
        return;
    }

    m_selectedDeviceIndex = index;
    m_fullBatch = m_devices.at(index).fullBatch;
    m_sessions = m_devices.at(index).sessions;
    m_sessionLabels = m_devices.at(index).sessionLabels;
    m_selectedSessionIndex = -1;
    emit statisticsChanged();

    // Default to this device's newest session; the user can pick an older one without
    // re-reading the card (selectSession() only re-slices already-parsed data).
    if (!m_sessions.isEmpty())
        selectSession(m_sessions.size() - 1);
}

QString SDManager::selectedDeviceModel() const
{
    return (m_selectedDeviceIndex >= 0 && m_selectedDeviceIndex < m_devices.size())
               ? m_devices.at(m_selectedDeviceIndex).header.model
               : QString();
}

QString SDManager::selectedDeviceSerial() const
{
    return (m_selectedDeviceIndex >= 0 && m_selectedDeviceIndex < m_devices.size())
               ? m_devices.at(m_selectedDeviceIndex).header.serial
               : QString();
}

QString SDManager::selectedDeviceNextCalibrationDate() const
{
    if (m_selectedDeviceIndex < 0 || m_selectedDeviceIndex >= m_devices.size())
        return QString();
    const QDate production = m_devices.at(m_selectedDeviceIndex).header.productionDate;
    if (!production.isValid())
        return QString();
    // Same rule as the reference tool's thReCheckDate: production date + 2 years.
    return production.addYears(2).toString("dd.MM.yyyy");
}

bool SDManager::hasControlRange(Sensors::ReadingType type) const
{
    if (m_selectedDeviceIndex < 0 || m_selectedDeviceIndex >= m_devices.size())
        return false;
    return m_devices.at(m_selectedDeviceIndex).ranges.count(type) > 0;
}

int SDManager::controlRangeLower(Sensors::ReadingType type) const
{
    if (!hasControlRange(type))
        return 0;
    return m_devices.at(m_selectedDeviceIndex).ranges.at(type).first;
}

int SDManager::controlRangeUpper(Sensors::ReadingType type) const
{
    if (!hasControlRange(type))
        return 0;
    return m_devices.at(m_selectedDeviceIndex).ranges.at(type).second;
}

QString SDManager::lastModelType() const
{
    // Kept under the old name for existing callers; the model now comes from the block
    // header of the selected device, not from the (legacy) readFile() argument.
    return selectedDeviceModel();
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
