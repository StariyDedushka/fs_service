// test_log_decompression.cpp
//
// Regression for the decompression stage between a device/SD batch and every report.
// The old implementation started at index 1, dropping the first measurement and
// labelling each remaining value with the PREVIOUS timestamp. On the customer's
// 16.08.2026 SD session that turned 12 raw points (15:43..15:54) into 11 rows
// (15:43..15:53) with all values shifted by one interval -- and a 4879-point live
// session was then decimated for charts, but that decimated sample was also exported
// as the report table (119 rows, one every 41st minute).
//
// Also locks the violation statistics: humidity must count towards "norm" time and
// under/over-humid durations must not be swapped.
#include <QtTest>

#include <QDateTime>

#include "logprocessor.h"

namespace {
Data::LogPoint pointAt(qint64 timestamp, float temp, float humidity,
                       int amount = 1, bool interpolated = false)
{
    Data::LogPoint point;
    point.timestamp = static_cast<quint64>(timestamp);
    point.tempCIn = temp;
    point.humidityIn = humidity;
    point.amount = amount;
    point.interpolated = interpolated;
    return point;
}
} // namespace

class TestLogDecompression : public QObject
{
    Q_OBJECT

private slots:
    void keepsFirstPointAndTimestamps();
    void expandsMergedSi3kGroup();
    void interpolatesGroupEndingAtPointValue();
    void humidityCountsAsViolationTime();
    void disabledHumidityControlClearsFlags();
    void decimationKeepsLastPoint();
};

void TestLogDecompression::keepsFirstPointAndTimestamps()
{
    LogProcessor processor;
    const qint64 t0 = QDateTime(QDate(2026, 8, 16), QTime(15, 43)).toSecsSinceEpoch();
    const QVector<Data::LogPoint> input = {
        pointAt(t0, 26.1f, 58.8f),
        pointAt(t0 + 60, 26.0f, 58.8f),
        pointAt(t0 + 120, 25.9f, 58.8f),
    };

    const QVector<Data::LogPoint> out = processor.decompressLogs(input, 1);
    QCOMPARE(out.size(), 3);
    for (int i = 0; i < out.size(); ++i) {
        QCOMPARE(out.at(i).timestamp, input.at(i).timestamp);
        QCOMPARE(out.at(i).tempCIn, input.at(i).tempCIn);
        QCOMPARE(out.at(i).humidityIn, input.at(i).humidityIn);
    }
}

void TestLogDecompression::expandsMergedSi3kGroup()
{
    LogProcessor processor;
    const qint64 t0 = QDateTime(QDate(2026, 9, 29), QTime(12, 0)).toSecsSinceEpoch();
    const QVector<Data::LogPoint> input = {
        pointAt(t0, 10.0f, 0.0f, 3),
        pointAt(t0 + 180, 11.0f, 0.0f, 1),
    };

    const QVector<Data::LogPoint> out = processor.decompressLogs(input, 1);
    QCOMPARE(out.size(), 4);
    QCOMPARE(out.at(0).timestamp, quint64(t0));
    QCOMPARE(out.at(1).timestamp, quint64(t0 + 60));
    QCOMPARE(out.at(2).timestamp, quint64(t0 + 120));
    QCOMPARE(out.at(3).timestamp, quint64(t0 + 180));
    for (int i = 0; i < 3; ++i)
        QCOMPARE(out.at(i).tempCIn, 10.0f);
    QCOMPARE(out.at(3).tempCIn, 11.0f);
    for (const auto &point : out)
        QCOMPARE(point.amount, 1);
}

void TestLogDecompression::interpolatesGroupEndingAtPointValue()
{
    LogProcessor processor;
    const qint64 t0 = QDateTime(QDate(2026, 9, 29), QTime(12, 0)).toSecsSinceEpoch();
    const QVector<Data::LogPoint> input = {
        pointAt(t0, 10.0f, 0.0f, 1),
        pointAt(t0 + 120, 16.0f, 0.0f, 3, true),
    };

    const QVector<Data::LogPoint> out = processor.decompressLogs(input, 1);
    QCOMPARE(out.size(), 4);
    QCOMPARE(out.at(1).timestamp, quint64(t0 + 120));
    QCOMPARE(out.at(2).timestamp, quint64(t0 + 180));
    QCOMPARE(out.at(3).timestamp, quint64(t0 + 240));
    QCOMPARE(out.at(1).tempCIn, 12.0f);
    QCOMPARE(out.at(2).tempCIn, 14.0f);
    QCOMPARE(out.at(3).tempCIn, 16.0f);
}

void TestLogDecompression::humidityCountsAsViolationTime()
{
    LogProcessor processor;
    Data::LogPoint dry = pointAt(0, 20.0f, 40.0f);
    dry.tooDry = true;
    Data::LogPoint humid = pointAt(60, 20.0f, 90.0f);
    humid.tooHumid = true;
    const QVector<Data::LogPoint> data = {dry, humid};

    QCOMPARE(processor.calculateNormTime(data, 1), qint64(0));
    QCOMPARE(processor.calculateUnderHumidTime(data, 1), qint64(1));
    QCOMPARE(processor.calculateOverHumidTime(data, 1), qint64(1));
    QCOMPARE(processor.calculateViolationTime(data, 1), qint64(2));
}

void TestLogDecompression::disabledHumidityControlClearsFlags()
{
    LogProcessor processor;
    Data::LogPoint dry = pointAt(0, 20.0f, 40.0f);
    dry.tooDry = true;
    Data::LogPoint humid = pointAt(60, 20.0f, 90.0f);
    humid.tooHumid = true;
    QVector<Data::LogPoint> data = {dry, humid};

    processor.scoreRecords(data, 15.0f, 30.0f, 0.0f, 0.0f); // humidity control off
    QVERIFY(!data.at(0).tooDry);
    QVERIFY(!data.at(1).tooHumid);

    processor.scoreRecords(data, 15.0f, 30.0f, 65.0f, 80.0f);
    QVERIFY(data.at(0).tooDry);
    QVERIFY(!data.at(1).tooDry);
    QVERIFY(!data.at(0).tooHot);
    QVERIFY(!data.at(0).tooCold);
}

void TestLogDecompression::decimationKeepsLastPoint()
{
    LogProcessor processor;
    const qint64 t0 = QDateTime(QDate(2026, 11, 6), QTime(14, 40)).toSecsSinceEpoch();
    QVector<Data::LogPoint> data;
    for (int i = 0; i < 100; ++i)
        data.append(pointAt(t0 + i * 60, 20.0f + i * 0.1f, 40.0f));

    processor.decimateToSize(data, 10);
    QVERIFY(data.size() <= 11);
    QCOMPARE(data.first().timestamp, quint64(t0));
    // The chart must end at the report period's last timestamp (23:57, not 23:18).
    QCOMPARE(data.last().timestamp, quint64(t0 + 99 * 60));
}

QTEST_GUILESS_MAIN(TestLogDecompression)
#include "test_log_decompression.moc"
