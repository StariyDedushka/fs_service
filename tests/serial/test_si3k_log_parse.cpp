// test_si3k_log_parse.cpp
//
// SI-3K log framing has two traps that made a full night look like 42 minutes of
// 2016 data:
//  1. The payload is binary and may contain 0x3B (';'). SerialManager builds
//     <log bytes> + ';' + <8 timestamp bytes>, so the separator is at a KNOWN index;
//     searching for the first ';' truncated the log and decoded garbage as the date.
//  2. Each 2-byte record carries `amount` measurements; timestamps must advance by
//     amount*interval, not by record index.
#include <QtTest>

#include <QDateTime>
#include <QFile>

#include "protocolsi3k.h"
#include "logrepository.h"

namespace {
// Real EEPROM log-timestamp bytes from the 13.11.2026 device session:
// start 13.11.2026 01:38, end 13.11.2026 12:42.
const QByteArray kTimestampBytes = QByteArray::fromHex("356dbcc1356dbd4c");

QByteArray makeRecord(int amount, int tempDeci)
{
    // decodeLogOffset() calls decodeRecord(b1, b0) where b0 = first byte,
    // b1 = second byte; decodeRecord builds raw = b0 | b1<<8. So the two bytes on
    // the wire are big-endian: [high, low].
    const quint16 raw = quint16((amount & 0xF) << 12) | quint16(tempDeci & 0x7FF);
    QByteArray record;
    record.append(char((raw >> 8) & 0xFF));
    record.append(char(raw & 0xFF));
    return record;
}
} // namespace

class TestSi3kLogParse : public QObject
{
    Q_OBJECT

private slots:
    void separatorInsideBinaryPayloadDoesNotTruncate();
    void timestampsAdvanceByAmount();
    void realCapturedLogIfProvided();
};

void TestSi3kLogParse::separatorInsideBinaryPayloadDoesNotTruncate()
{
    // Second record contains 0x3B as its low byte (temperature bits 0x13B).
    QByteArray logs = makeRecord(2, 0x0FA) + makeRecord(2, 0x13B) + makeRecord(2, 0x0F0);
    QVERIFY(logs.contains(';')); // 0x3B is present INSIDE the binary payload

    QByteArray raw = logs + ';' + kTimestampBytes;

    ProtocolSi3k protocol;
    const QVector<Data::LogPoint> points = protocol.parseLogs(raw, 2);

    QCOMPARE(points.size(), 3); // not 1, which is what indexOf(';') produced
    QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(points.first().timestamp)),
             QDateTime(QDate(2026, 11, 13), QTime(1, 38)));
}

void TestSi3kLogParse::timestampsAdvanceByAmount()
{
    // Three records x amount=2 x 2-minute interval => 8, 12, 16 minutes after start.
    QByteArray raw = makeRecord(2, 0x0FA) + makeRecord(2, 0x0FA) + makeRecord(2, 0x0FA)
                     + ';' + kTimestampBytes;

    ProtocolSi3k protocol;
    const QVector<Data::LogPoint> points = protocol.parseLogs(raw, 2);
    QCOMPARE(points.size(), 3);
    const qint64 start = QDateTime(QDate(2026, 11, 13), QTime(1, 38)).toSecsSinceEpoch();
    QCOMPARE(static_cast<qint64>(points.at(0).timestamp), start);
    QCOMPARE(static_cast<qint64>(points.at(1).timestamp), start + 4 * 60);
    QCOMPARE(static_cast<qint64>(points.at(2).timestamp), start + 8 * 60);
}

void TestSi3kLogParse::realCapturedLogIfProvided()
{
    const QString logPath = qEnvironmentVariable("FS_SERVICE_SI3K_LOG_FILE");
    const QString tsPath = qEnvironmentVariable("FS_SERVICE_SI3K_TS_FILE");
    if (logPath.isEmpty() || tsPath.isEmpty() || !QFile::exists(logPath) || !QFile::exists(tsPath))
        QSKIP("FS_SERVICE_SI3K_LOG_FILE/FS_SERVICE_SI3K_TS_FILE not set");

    QFile logFile(logPath);
    QFile tsFile(tsPath);
    QVERIFY(logFile.open(QIODevice::ReadOnly));
    QVERIFY(tsFile.open(QIODevice::ReadOnly));
    const QByteArray logs = logFile.readAll();
    const QByteArray ts = tsFile.readAll();
    QCOMPARE(ts.size(), 8);

    ProtocolSi3k protocol;
    const auto [start, end] = protocol.parseLogStartEndTime(ts);
    QCOMPARE(start, QDateTime(QDate(2026, 11, 13), QTime(1, 38)));
    QCOMPARE(end, QDateTime(QDate(2026, 11, 13), QTime(12, 42)));

    const QVector<Data::LogPoint> points = protocol.parseLogs(logs + ';' + ts, 2);
    QVERIFY2(points.size() > 150, qPrintable(QString::number(points.size())));
    QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(points.first().timestamp)), start);
    const QDateTime last = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(points.last().timestamp));
    QVERIFY2(last.date() == QDate(2026, 11, 13) && last.time() > QTime(10, 0),
             qPrintable(last.toString("dd.MM.yyyy hh:mm")));

    // Full pipeline: LogRepository must expand each record's `amount` into that many
    // points without overlapping the next record, ending at the device's 12:42 end.
    LogRepository repository;
    repository.setLogData(points, -40, 50, 0, 0);
    const QVector<Data::LogPoint> reportData = repository.getReportLogData();
    QVERIFY2(reportData.size() >= 300, qPrintable(QString::number(reportData.size())));
    QCOMPARE(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(reportData.first().timestamp)), start);
    const QDateTime reportLast = QDateTime::fromSecsSinceEpoch(
        static_cast<qint64>(reportData.last().timestamp));
    QVERIFY2(reportLast >= QDateTime(QDate(2026, 11, 13), QTime(12, 30)),
             qPrintable(reportLast.toString("dd.MM.yyyy hh:mm")));
    QVERIFY2(reportLast <= end, qPrintable(reportLast.toString("dd.MM.yyyy hh:mm")));

    // Same data against the real norm range (2..25 °C): the night spent >10 h above
    // 25 °C, so the report must be able to see a non-zero violation duration (this
    // drives "РЕЗУЛЬТАТ РЕГИСТРАЦИИ", which used to print НОРМА).
    LogRepository scored;
    scored.setLogData(points, 2, 25, 0, 0);
    QVERIFY2(scored.getViolationMinutes() > 0,
             qPrintable(QString::number(scored.getViolationMinutes())));
}

QTEST_GUILESS_MAIN(TestSi3kLogParse)
#include "test_si3k_log_parse.moc"
