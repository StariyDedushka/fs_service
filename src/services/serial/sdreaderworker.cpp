// sdreaderworker.cpp
#include "sdreaderworker.h"
#include "sdlogextractor.h"
#include <QFile>

SDReaderWorker::SDReaderWorker(QObject *parent)
    : QObject(parent)
{
}

void SDReaderWorker::readFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        emit error(QStringLiteral("Couldn't open SD data file: %1").arg(filePath));
        return;
    }

    QByteArray data = file.readAll();
    file.close();

    if (data.isEmpty()) {
        emit error(QStringLiteral("SD data file is empty: %1").arg(filePath));
        return;
    }
    if (data.size() <= 512) {
        emit error(QStringLiteral("SD data file is shorter than the expected 512-byte "
                                  "header offset: %1").arg(filePath));
        return;
    }

    SdExtractionResult result = SdLogExtractor::extract(data);
    if (result.blockStream.isEmpty()) {
        emit error(QStringLiteral("No data blocks found in SD data file: %1").arg(filePath));
        return;
    }

    const QVector<SdDeviceBlock> blocks = SdLogExtractor::splitByHeader(result);
    if (blocks.isEmpty()) {
        emit error(QStringLiteral("SD data file has data records but no device block "
                                  "headers: %1").arg(filePath));
        return;
    }

    emit extracted(data.size(), blocks, result.unknownBlockCount);
}
