// test_journal_aggregator.cpp
//
// Locks down the twice-daily "Журнал регистрации" rule the customer complained
// about (R4/R10/R12) -- it is taken verbatim from their reference tool
// (FSTool, Journal::calculateRangeOfEachDay): split each day at 12:00, mean per
// half, 08:00 row = before noon, 20:00 row = noon onward, blank when empty.
#include <QtTest>

#include <QDate>
#include <QDateTime>
#include <QTime>

#include "journalaggregator.h"

namespace {
Data::LogPoint point(const QDate &date, const QTime &time,
                     float tempIn, float humidIn, float tempOut, float humidOut)
{
    Data::LogPoint p;
    p.timestamp = static_cast<quint64>(QDateTime(date, time).toSecsSinceEpoch());
    p.tempCIn = tempIn;
    p.humidityIn = humidIn;
    p.tempCOut = tempOut;
    p.humidityOut = humidOut;
    return p;
}
} // namespace

class TestJournalAggregator : public QObject
{
    Q_OBJECT

private slots:
    void splitsDayAtNoonAndAveragesEachHalf();
    void emptyHalfIsLeftBlank();
    void externalSensorUsesOutColumns();
    void onlyDaysWithEntriesGetRows();
    void noonBelongsToSecondHalf();
};

void TestJournalAggregator::splitsDayAtNoonAndAveragesEachHalf()
{
    const QDate day(2026, 9, 29);
    ProcessedLogBatch data{
        point(day, QTime(9, 0), 10.0f, 40.0f, 100.0f, 200.0f),
        point(day, QTime(11, 0), 20.0f, 50.0f, 100.0f, 200.0f),
        point(day, QTime(13, 0), 30.0f, 60.0f, 100.0f, 200.0f),
        point(day, QTime(14, 5), 40.0f, 80.0f, 100.0f, 200.0f),
    };

    const auto rows = JournalAggregator::buildRows(data, false);

    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(0).time, QStringLiteral("08:00"));
    QCOMPARE(rows.at(0).temp, QStringLiteral("15,0"));   // (10 + 20) / 2
    QCOMPARE(rows.at(0).humid, QStringLiteral("45,0"));  // (40 + 50) / 2
    QCOMPARE(rows.at(1).time, QStringLiteral("20:00"));
    QCOMPARE(rows.at(1).temp, QStringLiteral("35,0"));   // (30 + 40) / 2
    QCOMPARE(rows.at(1).humid, QStringLiteral("70,0"));  // (60 + 80) / 2
}

void TestJournalAggregator::emptyHalfIsLeftBlank()
{
    // The customer's exact scenario: a session that only ran 12:30-14:05. The 08:00
    // row must stay empty; everything belongs to the 20:00 row.
    const QDate day(2026, 9, 29);
    ProcessedLogBatch data{
        point(day, QTime(12, 30), 30.0f, 60.0f, 0.0f, 0.0f),
        point(day, QTime(14, 5), 32.0f, 62.0f, 0.0f, 0.0f),
    };

    const auto rows = JournalAggregator::buildRows(data, false);

    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(0).time, QStringLiteral("08:00"));
    QVERIFY(rows.at(0).temp.isEmpty());
    QVERIFY(rows.at(0).humid.isEmpty());
    QCOMPARE(rows.at(1).time, QStringLiteral("20:00"));
    QCOMPARE(rows.at(1).temp, QStringLiteral("31,0"));
    QCOMPARE(rows.at(1).humid, QStringLiteral("61,0"));
}

void TestJournalAggregator::externalSensorUsesOutColumns()
{
    const QDate day(2026, 9, 29);
    ProcessedLogBatch data{
        point(day, QTime(9, 0), 1.0f, 2.0f, -10.0f, 55.0f),
        point(day, QTime(10, 0), 3.0f, 4.0f, -20.0f, 65.0f),
    };

    const auto rows = JournalAggregator::buildRows(data, true);

    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(0).temp, QStringLiteral("-15,0"));
    QCOMPARE(rows.at(0).humid, QStringLiteral("60,0"));
}

void TestJournalAggregator::onlyDaysWithEntriesGetRows()
{
    ProcessedLogBatch data{
        point(QDate(2026, 9, 28), QTime(10, 0), 10.0f, 40.0f, 0.0f, 0.0f),
        // 29.09 intentionally absent (no entries -> no padded row pair)
        point(QDate(2026, 9, 30), QTime(10, 0), 20.0f, 50.0f, 0.0f, 0.0f),
    };

    const auto rows = JournalAggregator::buildRows(data, false);

    QCOMPARE(rows.size(), 4);
    QCOMPARE(rows.at(0).date, QDate(2026, 9, 28));
    QCOMPARE(rows.at(1).date, QDate(2026, 9, 28));
    QCOMPARE(rows.at(2).date, QDate(2026, 9, 30));
    QCOMPARE(rows.at(3).date, QDate(2026, 9, 30));
}

void TestJournalAggregator::noonBelongsToSecondHalf()
{
    // Reference condition is `t < noon` for the first half, so exactly 12:00 is the
    // second (20:00) half.
    const QDate day(2026, 9, 29);
    ProcessedLogBatch data{
        point(day, QTime(12, 0), 25.0f, 55.0f, 0.0f, 0.0f),
    };

    const auto rows = JournalAggregator::buildRows(data, false);

    QCOMPARE(rows.size(), 2);
    QVERIFY(rows.at(0).temp.isEmpty());
    QCOMPARE(rows.at(1).temp, QStringLiteral("25,0"));
}

QTEST_GUILESS_MAIN(TestJournalAggregator)
#include "test_journal_aggregator.moc"
