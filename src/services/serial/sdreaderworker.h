// sdreaderworker.h
#ifndef SDREADERWORKER_H
#define SDREADERWORKER_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QVector>

#include "sdblockheader.h"

// Owns the actual file I/O for reading an SD data file — lives on its own worker
// thread (mirroring SerialManager's thread ownership pattern in ApplicationContext) so
// a large file read never blocks the UI. Knows nothing about device protocols; it only
// produces the raw bytes SdLogExtractor extracts and hands them upward unchanged.
class SDReaderWorker : public QObject
{
    Q_OBJECT

public:
    explicit SDReaderWorker(QObject *parent = nullptr);

public slots:
    void readFile(const QString &filePath);

signals:
    // One entry per block header (device + its 6-byte record stream). Splitting here,
    // on the worker thread, is what lets a card holding both 102 and 212 data be parsed
    // with the right protocol per block instead of everything being merged.
    void extracted(qint64 fileSizeBytes, const QVector<SdDeviceBlock> &blocks,
                   int unknownBlockCount);
    void error(const QString &message);
};

#endif // SDREADERWORKER_H
