// sdblockheader.h
#ifndef SDBLOCKHEADER_H
#define SDBLOCKHEADER_H

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>
#include <QVector>

// One data-block header on a FARMSIBSD card (TH_Data.bin).
//
// Layout reverse-engineered by the customer's reference tool and confirmed on a real
// card: every block starts with a 512-byte header sector (byte0 = 1, bytes1..3 =
// 0xAA 0xBB 0xCC). Unlike what this app assumed for years, the header DOES carry
// device identity -- that is how the reference tool labels each block with
// "Данные с Изделия №212_______000022" -- plus the block's first/last data time.
//
// Offsets (from the reference's THeader record):
//   0x00 flags (1 + AA BB CC), 0x04 byte length, 0x08 block length in sectors,
//   0x10..0x1F THSN: "212" + spaces + 6 serial digits,
//   0x20..0x2B MCU UID, 0x2C..0x2F production/calibration date (BCD-ish),
//   0x70..0x75 first data timestamp, 0x80..0x85 last data timestamp.
struct SdBlockHeader
{
    qint64 startOffset = -1;
    int sector = -1;
    int sectorCount = 0;
    int dataByteLength = 0;
    QString model;   // "102" / "212"
    QString serial;  // six digits, e.g. "000022"
    QDate productionDate;  // factory calibration date; reports print it + 2 years
    QDateTime firstData;
    QDateTime lastData;

    bool isValid() const { return startOffset >= 0 && !model.isEmpty() && sectorCount > 0; }
    QString displayLabel() const;
};

Q_DECLARE_METATYPE(SdBlockHeader)

// A header together with the 6-byte record stream that follows it.
struct SdDeviceBlock
{
    SdBlockHeader header;
    QByteArray stream;
};

Q_DECLARE_METATYPE(SdDeviceBlock)
Q_DECLARE_METATYPE(QVector<SdDeviceBlock>)

namespace SdBlockHeaderParser {
// Returns an invalid header if the bytes at `offset` are not a block header.
SdBlockHeader parse(const QByteArray &fileData, qint64 offset);
// 6-byte day/minute record used for the header's first/last data timestamps and for
// ServicePoints. Decoded big-endian: low 11 bits = minute of day, next 16 = days
// since 2015-01-01 (the reference's decodeDataRecord()).
QDateTime decodeTimeRecord(const quint8 *sixBytes);
}

#endif // SDBLOCKHEADER_H
