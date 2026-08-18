// sdmanager.cpp
#include "sdmanager.h"
#include "sdreaderworker.h"
#include "abstractserialprotocol.h"
#include "protocol102.h"
#include "protocol212.h"
#include "logging.h"
#include <QThread>
#include <QDir>
#include <QStorageInfo>

SDManager::SDManager(QObject *parent)
    : QObject(parent)
{
    m_thread = new QThread(this);
    m_worker = new SDReaderWorker();
    m_worker->moveToThread(m_thread);

    connect(m_worker, &SDReaderWorker::extracted, this, &SDManager::onExtracted, Qt::QueuedConnection);
    connect(m_worker, &SDReaderWorker::error, this, &SDManager::onWorkerError, Qt::QueuedConnection);

    m_thread->start();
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

    QMetaObject::invokeMethod(m_worker, [this, filePath]() {
        m_worker->readFile(filePath);
    }, Qt::QueuedConnection);
}

void SDManager::onExtracted(const QByteArray &headerSectorPayload, const QByteArray &blockStream,
                            int unknownBlockCount)
{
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

    // parseLogs() reads its Days/Minutes header at a fixed byte offset from the start
    // of the buffer it's given. The header sector's payload is prepended here on the
    // (unverified) assumption that it carries the same header shape parseLogs() already
    // expects from a serial response — see docs/claude/sd-card.md before trusting the
    // resulting timestamps against a real file.
    QByteArray combined = headerSectorPayload + blockStream;
    // interval is unused by Protocol102/Protocol212's parseLogs() (confirmed via their
    // own Q_UNUSED(interval)) — passing 1 to match SerialManager's own default.
    ProcessedLogBatch batch = protocol->parseLogs(combined, 1);

    if (batch.isEmpty()) {
        emit error(QStringLiteral("SD data parsed to zero log points"));
        emit finished();
        return;
    }

    emit logDataReady(batch);
    emit finished();
}

void SDManager::onWorkerError(const QString &message)
{
    Logger::logError(QString("SD read error: %1").arg(message));
    emit error(message);
    emit finished();
}

QString SDManager::findDefaultDataFile() const
{
    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    for (const QStorageInfo &volume : volumes) {
        if (volume.isValid() && volume.isReady() && volume.name() == m_sdVolumeName) {
            QDir dir(volume.rootPath());
            for (const QString &file : dir.entryList(QDir::Files)) {
                if (file.contains(QStringLiteral("TH_Data.bin")))
                    return dir.absoluteFilePath(file);
            }
        }
    }
    return QString();
}
