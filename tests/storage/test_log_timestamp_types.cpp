// Regression test for the Windows-only "1943 to 1943" log date-range bug — see
// docs/claude/windows-epoch-forensics.md for the full root-cause analysis.
//
// Root cause: several places in the log-timestamp pipeline (LogRepository::
// m_logStartTime/m_logEndTime and getLogsStartTime()/getLogsEndTime(), Data::
// Inspection::timeStart/timeEnd, SerialManager::m_lastLogStartTime,
// AbstractSerialProtocol::parseInspectionDateTime()) used `long` to hold Unix
// epoch-second values. `long` is 8 bytes on Linux (LP64) but only 4 bytes on
// Windows (LLP64, both MSVC and MinGW-w64) — a well-known cross-platform footgun.
// Fixed by switching every one of these to `qint64` (matching Data::LogPoint::
// timestamp, which was already the correct `quint64`).
//
// This test can't literally reproduce a 32-bit `long` on this (Linux, LP64)
// machine — Linux's `long` is 64-bit, so the original bug never reproduced here in
// the first place. What it *can* do, and does, is prove the public API round-trips
// a timestamp value that would NOT survive a 32-bit type at all (regardless of
// platform) — guarding against a future regression back to a fixed-32-bit type
// (`long` on Windows, or accidentally `int`/`qint32` anywhere), not just against
// the specific `long` keyword reappearing.

#include <QtTest/QtTest>
#include "logrepository.h"

namespace {
// LogPoint has no default member initializers -- value-initialize first so every
// field is zeroed, then set only what this test actually cares about.
Data::LogPoint makePoint(quint64 timestamp)
{
    Data::LogPoint p{};
    p.timestamp = timestamp;
    p.amount = 1;
    p.interpolated = false;
    p.tempCIn = 20.0f;
    p.humidityIn = 50.0f;
    return p;
}
}

class TestLogTimestampTypes : public QObject
{
    Q_OBJECT

private slots:
    // A timestamp intentionally chosen to exceed INT32_MAX (2,147,483,647) --
    // representable in a 64-bit type but not a 32-bit one, signed or unsigned modulo
    // truncation. If getLogsStartTime()/getLogsEndTime() (or anything they read
    // from) narrowed through a 32-bit type anywhere along the way, this exact value
    // would come back wrong.
    void logStartEndTime_survivesA64BitOnlyTimestamp()
    {
        constexpr quint64 kBeyond32Bit = 3'000'000'000ULL; // ~2065, > INT32_MAX
        constexpr quint64 kStepSecs = 3600ULL;

        LogRepository repo;
        // LogRepository::decompressLogs() uses the *first* point purely as a timing
        // reference (its own timestamp is never itself emitted as an output point --
        // see logprocessor.cpp) -- three evenly-spaced input points are the minimum
        // needed to get two genuinely distinct output timestamps back out.
        QVector<Data::LogPoint> points{
            makePoint(kBeyond32Bit),
            makePoint(kBeyond32Bit + kStepSecs),
            makePoint(kBeyond32Bit + 2 * kStepSecs),
        };

        repo.setLogData(points, 0, 100, 0, 100);

        QCOMPARE(repo.getLogsStartTime(), static_cast<qint64>(kBeyond32Bit));
        QCOMPARE(repo.getLogsEndTime(), static_cast<qint64>(kBeyond32Bit + kStepSecs));
    }

    // Data::Inspection is the other struct that used to be `long timeStart/timeEnd`
    // -- confirm it's declared wide enough to hold the same class of value directly,
    // independent of LogRepository.
    void inspectionStruct_fieldsAreAtLeast64Bit()
    {
        QCOMPARE(sizeof(Data::Inspection::timeStart), sizeof(qint64));
        QCOMPARE(sizeof(Data::Inspection::timeEnd), sizeof(qint64));

        Data::Inspection inspection;
        inspection.timeStart = 3'000'000'000LL;
        inspection.timeEnd = 3'000'003'600LL;
        QCOMPARE(inspection.timeStart, 3'000'000'000LL);
        QCOMPARE(inspection.timeEnd, 3'000'003'600LL);
    }
};

QTEST_APPLESS_MAIN(TestLogTimestampTypes)
#include "test_log_timestamp_types.moc"
