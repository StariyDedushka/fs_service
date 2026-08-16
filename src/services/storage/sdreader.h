#ifndef SDREADER_H
#define SDREADER_H

#include <QtCore>
#include "unifiedinfostorage.h"
#include "logging.h"

class SDReader : public QObject {
    Q_OBJECT

public:
    SDReader();
    explicit SDReader(UnifiedInfoStorage *storage, QObject *parent = nullptr);
    Q_INVOKABLE void readLogs();

signals:
    void readingFinished();

private:
    QVector<Data::LogPoint> parseLogs(QByteArray& data);
    QString findVolume(const QString& name) const;
    QString findBinaryFile(const QString& volume) const;
    UnifiedInfoStorage *m_storage = nullptr;
    QFile m_file;
    QString m_SdName = "FARMSIBSD";
    // utility function for selective bit extraction from data
    uint16_t selectBits(const QByteArray& data, uint8_t& startBit, uint8_t length, uint32_t iter);
};

#endif