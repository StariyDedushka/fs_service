// sdlogextractor.h
#ifndef SDLOGEXTRACTOR_H
#define SDLOGEXTRACTOR_H

#include <QByteArray>
#include <QVector>

#include "sdblockheader.h"

// Container-format extraction result. Neither field here is interpreted —
// SdLogExtractor only strips SD-specific container framing, it does not decode device
// log data. See docs/claude/sd-card.md.
struct SdExtractionResult
{
    // Raw payload of the first "01 AA BB CC" header sector encountered (everything
    // after the 4-byte marker, up to the sector boundary), verbatim. Empty if none was
    // found. Its actual purpose is unknown — the reference C# tool never reads it
    // either, just skips it. Originally assumed to carry the Days/Minutes header
    // AbstractSerialProtocol::parseLogs() reads at its own fixed offset; that assumption
    // was WRONG (confirmed once the reference's ServicePoint/DataPoint classes were
    // available — SD timing is anchored per-ServicePoint-block instead, see
    // SdTimestampResolver) and is no longer used anywhere in the pipeline. Kept captured
    // here only in case it's useful for future diagnostics.
    QByteArray headerSectorPayload;

    // Concatenated 6-byte DataPoint/ServicePoint blocks, in file order, with all
    // container/framing bytes (512-byte lead-in, 02/03 A5 special blocks, sector
    // markers, trailing zero padding) stripped out. AbstractSerialProtocol::parseLogs()
    // already does its own DataPoint/ServicePoint classification on exactly this 6-byte
    // block shape — this class does not duplicate that decoding.
    QByteArray blockStream;

    // Diagnostic only — count of 6-byte blocks that matched none of the known cases.
    // Not surfaced any further than a log line; no point building structure around it
    // unless something downstream actually needs it.
    int unknownBlockCount = 0;

    // Every block header encountered, in file order. Unlike the old assumption, these
    // DO identify the device (model + 6-digit serial) and the block's first/last data
    // time — the reference tool labels blocks straight from them.
    QVector<SdBlockHeader> headers;

    // Parallel to blockStream's 6-byte records: index into `headers` of the block each
    // record belongs to (-1 before the first header). Lets the caller split one card
    // that carries 102 and 212 data into per-device streams instead of parsing
    // everything with one protocol.
    QVector<int> blockHeaderIndex;
};

// Ported from a reference C# tool (THDataParser/Form1.cs) that reverse-engineered the
// 102/212 SD card log file format. This is a deliberately literal, byte-for-byte
// translation of that tool's file-walking control flow — including two quirks
// preserved on purpose rather than "fixed":
//
// 1. Whenever the leading byte of a block is exactly 0x02 or 0x03, the very next byte
//    is always consumed to check it against 0xA5, regardless of whether it matches. If
//    it doesn't, that byte is discarded (never stored) and the block falls through to
//    unclassified-block handling with a FRESH read for its second byte onward. One
//    consequence: a genuine "02 AA BB CC" data-sector marker can never actually be
//    detected via this path — the 0xAA gets consumed and discarded by the 0x02/0xA5
//    check before the data-sector check ever sees it. The data-sector detection below
//    is kept for structural fidelity to the source, not because it's reachable.
// 2. The header-sector skip reads 2 bytes more than a clean 512-byte sector boundary
//    (508 bytes via its own skip loop, on top of 2 bytes already consumed as part of
//    the initial 6-byte block read, plus the 4-byte marker — 514 total).
//
// Both are exactly what the reference implementation does; they are not something this
// port introduced. See docs/claude/sd-card.md for the full reasoning.
class SdLogExtractor
{
public:
    static SdExtractionResult extract(const QByteArray &fileData);
    // Groups blockStream into one 6-byte-record stream per block header, keeping the
    // original file order inside each group. Records that precede every header are
    // dropped (nothing identifies their device).
    static QVector<SdDeviceBlock> splitByHeader(const SdExtractionResult &result);
};

#endif // SDLOGEXTRACTOR_H
