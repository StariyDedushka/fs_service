// sdlogextractor.cpp
#include "sdlogextractor.h"
#include <QVector>

namespace {

constexpr qsizetype SdDataOffset = 512;
constexpr int SdZeroRunLimit = 1024;        // consecutive top-level zero bytes -> stop
constexpr int SdTrailingZeroPointCheck = 9; // "last 9 points all zero" -> stop (see .h)

bool isAllZero(const uint8_t data[6])
{
    for (int i = 0; i < 6; ++i) {
        if (data[i] != 0)
            return false;
    }
    return true;
}

// Mirrors the C# reference's `stream.ReadByte()`: returns 0xFF once past the end of the
// buffer (matching `(byte)(-1)`) instead of reading out of bounds.
uint8_t readByte(const QByteArray &data, qsizetype &pos)
{
    if (pos >= data.size()) {
        ++pos;
        return 0xFF;
    }
    return static_cast<uint8_t>(data[pos++]);
}

void readSix(const QByteArray &data, qsizetype &pos, uint8_t leading, uint8_t out[6])
{
    out[0] = leading;
    for (int i = 1; i < 6; ++i)
        out[i] = readByte(data, pos);
}

} // namespace

SdExtractionResult SdLogExtractor::extract(const QByteArray &fileData)
{
    SdExtractionResult result;

    if (fileData.size() <= SdDataOffset)
        return result;

    qsizetype pos = SdDataOffset;
    int zeroCounter = 0;
    bool headerCaptured = false;

    // Parallel to the C# reference's `points` list: one entry per block classified as
    // DataPoint/ServicePoint/UnknownPoint (never for discarded all-zero/sector blocks),
    // recording whether that block's 6 raw bytes were all zero — used by the "last 9
    // points all zero" end-of-data check below. Bounds-safe generalization of the
    // reference's `points.Count - 10` indexing, which goes negative (and would crash)
    // if fewer than 10 points exist yet — that's a necessary safety fix, not a
    // behavior change, since the original expression has no defined meaning there.
    QVector<bool> pointAllZeroFlags;

    auto lastPointsAllZero = [&](int n) -> bool {
        int count = pointAllZeroFlags.size();
        for (int i = count - 1; i >= 0 && i > count - 1 - n; --i) {
            if (!pointAllZeroFlags[i])
                return false;
        }
        return true;
    };

    // A fully-read 6-byte block that wasn't recognized as DataPoint/ServicePoint.
    // Returns true if extraction should stop entirely (end of data reached).
    auto handleUnclassified = [&](const uint8_t data[6]) -> bool {
        if (isAllZero(data)) {
            return lastPointsAllZero(SdTrailingZeroPointCheck);
        }
        if (data[0] == 0x01 && data[1] == 0xAA && data[2] == 0xBB && data[3] == 0xCC) {
            // Header sector. Capture its payload (everything after the 4-byte marker)
            // for the caller's use, then skip the rest of the sector — matching the
            // reference's exact skip range (i = 4..511, 508 more reads) even though,
            // combined with data[4]/data[5] already read, this consumes 2 bytes past a
            // clean 512-byte boundary. See the class doc comment.
            if (!headerCaptured) {
                result.headerSectorPayload.append(reinterpret_cast<const char*>(data) + 4, 2);
            }
            QByteArray tail;
            tail.reserve(508);
            for (int i = 4; i < 512; ++i)
                tail.append(static_cast<char>(readByte(fileData, pos)));
            if (!headerCaptured) {
                result.headerSectorPayload.append(tail);
                headerCaptured = true;
            }
            return false;
        }
        if (data[0] == 0x02 && data[1] == 0xAA && data[2] == 0xBB && data[3] == 0xCC) {
            // Data sector start. Per the class doc comment, unreachable via the normal
            // top-of-loop path in this port (and in the reference) — kept for fidelity.
            for (int i = 4; i < 7; ++i)
                readByte(fileData, pos);
            return false;
        }
        result.unknownBlockCount++;
        pointAllZeroFlags.append(false);
        return false;
    };

    while (pos < fileData.size()) {
        uint8_t b = readByte(fileData, pos);

        if (b == 0) {
            if (++zeroCounter >= SdZeroRunLimit)
                break;
        } else {
            zeroCounter = 0;
        }

        // "02 A5" / "03 A5" special block — see the class doc comment for why this
        // unconditionally consumes the next byte whenever b is 0x02 or 0x03.
        if (b == 0x02 || b == 0x03) {
            uint8_t peek = readByte(fileData, pos);
            if (peek == 0xA5)
                continue;
            uint8_t data[6];
            readSix(fileData, pos, b, data);
            if (handleUnclassified(data))
                break;
            continue;
        }

        uint8_t nibble = b >> 4;
        if (nibble == 1 || nibble == 2 || nibble == 3) {
            // DataPoint (nibble 1) or ServicePoint (nibble 2/3). Both are passed
            // through untouched — AbstractSerialProtocol::parseLogs() already performs
            // this exact same classification internally (flag1 vs flag2/flag3) on the
            // resulting block stream, so it isn't duplicated here.
            uint8_t data[6];
            readSix(fileData, pos, b, data);
            result.blockStream.append(reinterpret_cast<const char*>(data), 6);
            pointAllZeroFlags.append(false); // structurally can't be all-zero: byte[0]'s nibble is 1/2/3
            continue;
        }

        uint8_t data[6];
        readSix(fileData, pos, b, data);
        if (handleUnclassified(data))
            break;
    }

    return result;
}
