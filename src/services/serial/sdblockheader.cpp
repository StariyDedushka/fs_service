// sdblockheader.cpp
#include "sdblockheader.h"

#include <QTime>

namespace {

constexpr qint64 kHeaderSize = 512;
constexpr int kOffByteLength = 0x04;
constexpr int kOffSectorCount = 0x08;
constexpr int kOffThsn = 0x10;
constexpr int kOffThDate = 0x2C;
constexpr int kOffFirstData = 0x70;
constexpr int kOffLastData = 0x80;

quint32 readLe32(const QByteArray &data, int offset)
{
    return static_cast<quint8>(data.at(offset))
           | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 1))) << 8)
           | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 2))) << 16)
           | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 3))) << 24);
}

// The reference stores these as BCD-ish bytes but reads them as *hex strings*:
// years are the concatenation of the two hex digits of bytes 0 and 1 ("20" + "25"
// -> 2025), month/day are the hex representation read as decimal ("02", "10").
bool decodeProductionDate(const QByteArray &data, int offset, QDate *out)
{
    const auto hexValue = [&](int index) {
        const int byte = static_cast<quint8>(data.at(offset + index));
        return QString::number(byte, 16).toInt();
    };
    const int year = hexValue(0) * 100 + hexValue(1);
    const QDate date(year, hexValue(2), hexValue(3));
    if (!date.isValid())
        return false;
    *out = date;
    return true;
}

QString decodeSerial(const QByteArray &data, int offset)
{
    // THSN: bytes 0..9 are the model text padded with spaces; bytes 10..15 are the
    // serial digits stored as 0..9 (reference: add 48 if below ASCII '0').
    QString serial;
    for (int i = 10; i < 16; ++i) {
        int byte = static_cast<quint8>(data.at(offset + i));
        if (byte < 48)
            byte += 48;
        serial.append(QChar(byte));
    }
    return serial;
}

QString decodeModel(const QByteArray &data, int offset)
{
    QString model;
    for (int i = 0; i < 10; ++i) {
        const char c = data.at(offset + i);
        if (c == '\0' || c == ' ')
            break;
        model.append(QChar(static_cast<quint8>(c)));
    }
    return model;
}

} // namespace

QString SdBlockHeader::displayLabel() const
{
    return QStringLiteral("ТМФЦ-%1 №%2").arg(model, serial);
}

QDateTime SdBlockHeaderParser::decodeTimeRecord(const quint8 *sixBytes)
{
    quint64 value = 0;
    for (int i = 0; i < 6; ++i)
        value = (value << 8) | sixBytes[i];

    const int minuteOfDay = static_cast<int>(value & 0x7FF);
    const int daysSince2015 = static_cast<int>((value >> 11) & 0xFFFF);
    if (minuteOfDay >= 24 * 60)
        return {};
    const QDate date = QDate(2015, 1, 1).addDays(daysSince2015);
    if (!date.isValid())
        return {};
    return QDateTime(date, QTime(minuteOfDay / 60, minuteOfDay % 60));
}

SdBlockHeader SdBlockHeaderParser::parse(const QByteArray &fileData, qint64 offset)
{
    SdBlockHeader header;
    header.startOffset = offset;

    if (offset < 0 || offset + kHeaderSize > fileData.size())
        return header;

    const auto byteAt = [&](int relative) {
        return static_cast<quint8>(fileData.at(offset + relative));
    };
    if (byteAt(0) != 1 || byteAt(1) != 0xAA || byteAt(2) != 0xBB || byteAt(3) != 0xCC)
        return header;

    header.model = decodeModel(fileData, static_cast<int>(offset + kOffThsn));
    header.serial = decodeSerial(fileData, static_cast<int>(offset + kOffThsn));
    header.dataByteLength = static_cast<int>(readLe32(fileData, static_cast<int>(offset + kOffByteLength)));
    header.sectorCount = static_cast<int>(readLe32(fileData, static_cast<int>(offset + kOffSectorCount)));
    header.sector = static_cast<int>(offset / kHeaderSize);

    if (header.serial.size() != 6)
        header.serial = header.serial.rightJustified(6, QLatin1Char('0'));

    if (!decodeProductionDate(fileData, static_cast<int>(offset + kOffThDate), &header.productionDate))
        header.productionDate = QDate();

    quint8 first[6];
    quint8 last[6];
    for (int i = 0; i < 6; ++i) {
        first[i] = byteAt(kOffFirstData + i);
        last[i] = byteAt(kOffLastData + i);
    }
    header.firstData = decodeTimeRecord(first);
    header.lastData = decodeTimeRecord(last);

    if (header.sectorCount <= 0 || header.sectorCount > 1'000'000)
        header.startOffset = -1; // invalid

    return header;
}
