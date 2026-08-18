// sdtimestampresolver.h
#ifndef SDTIMESTAMPRESOLVER_H
#define SDTIMESTAMPRESOLVER_H

#include <QByteArray>
#include <QVector>

/**
 * @brief Computes the correct per-DataPoint timestamp for SD-sourced log data.
 *
 * The serial path (AbstractSerialProtocol::parseLogs()) times every DataPoint off a
 * single header read once at a fixed offset, then +60 seconds per subsequent point.
 * SD-stored logs use a genuinely different scheme: ServicePoint blocks are scattered
 * throughout the file, each carrying its own DaysSince2015 + MinuteInDay timestamp, and
 * every DataPoint is timed as (nearest preceding ServicePoint's time) + (its 0-based
 * position since that ServicePoint) minutes — resetting at each new ServicePoint. This
 * is confirmed by the reference C# source (FilePoint.cs's ServicePoint/DataPoint
 * classes, specifically DataPoint.SetDateTime(ServicePoint, int)), not inferred.
 *
 * parseLogs()'s own timestamps are therefore wrong for SD data (previously this landed
 * on 2015-01-01 — the base date parseLogs() falls back to when its offset-21 header
 * read finds a zero Days field, which is what happens when that offset lands inside
 * ordinary block content rather than an actual header). This class recomputes correct
 * timestamps separately; SDManager overwrites parseLogs()'s output with them, keeping
 * parseLogs()'s temperature/humidity decoding (confirmed bit-identical to the
 * reference's DataPoint decode) untouched.
 *
 * Operates on the same clean block stream SdLogExtractor produces — it does not walk
 * SD container framing itself.
 */
class SdTimestampResolver
{
public:
    struct Resolved {
        // False for a DataPoint that appears before any ServicePoint has been seen —
        // there is no anchor time for it, so it has no valid timestamp.
        bool valid = false;
        qint64 epochSeconds = 0;
    };

    // One entry per ServicePoint block found, in file order — diagnostic only, lets a
    // caller sanity-check the actual sequence of anchor times found (e.g. via logging)
    // instead of only seeing the final DataPoint timestamps. blockIndex is the block's
    // 0-based position within blockStream (i.e. byte offset / 6), not a byte offset.
    struct ServiceAnchor {
        int blockIndex = 0;
        qint64 epochSeconds = 0;
    };

    struct Result {
        // One entry per DataPoint block (leading nibble 1) found in blockStream, in the
        // same order AbstractSerialProtocol::parseLogs() produces its own DataPoint-only
        // output for the same buffer — see sdmanager.cpp for how the two get zipped
        // together.
        QVector<Resolved> dataPoints;
        QVector<ServiceAnchor> serviceAnchors;
    };

    static Result resolve(const QByteArray &blockStream);
};

#endif // SDTIMESTAMPRESOLVER_H
