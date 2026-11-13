// test_violation_table.cpp
//
// The SI-3K verdict is NOT "any excursion = violation". The device stores a dynamic
// tolerance table: for each temperature range it defines allowedDuration and whether
// that allowance is one-off (violationMinutes) or cumulative (totalMinutes). This test
// locks that policy and the "table not read yet" state.
#include <QtTest>

#include "tablemodelintervals.h"
#include "tablemodelviolations.h"

namespace {
TableIntervals::RangeTableEntry dataRow(int index, int allowedMinutes, bool cumulative)
{
    TableIntervals::RangeTableEntry entry;
    entry.index = index;
    entry.temperature = 404;
    entry.allowedDuration = allowedMinutes;
    entry.isCumulative = cumulative;
    entry.displayTemperatureOnly = false;
    entry.isNorm = false;
    return entry;
}

TableIntervals::RangeTableEntry boundaryRow(double temperature)
{
    TableIntervals::RangeTableEntry entry;
    entry.index = 404;
    entry.temperature = temperature;
    entry.allowedDuration = 404;
    entry.isCumulative = false;
    entry.displayTemperatureOnly = true;
    entry.isNorm = false;
    return entry;
}

TableViolations::ViolationCounters counter(int violationMinutes, int totalMinutes)
{
    TableViolations::ViolationCounters counters;
    counters.violationMinutes = violationMinutes;
    counters.totalMinutes = totalMinutes;
    return counters;
}
} // namespace

class TestViolationTable : public QObject
{
    Q_OBJECT

private slots:
    void verdictFollowsDeviceTable();
    void unreadTableIsNotAVerdict();
};

void TestViolationTable::verdictFollowsDeviceTable()
{
    QVector<TableIntervals::RangeTableEntry> ranges;
    ranges << boundaryRow(-40.0)
           << dataRow(1, 10, false)   // one-off: >10 min in a single excursion
           << boundaryRow(-18.0)
           << dataRow(2, 100, true)   // cumulative: >100 min total
           << boundaryRow(-10.0)
           << boundaryRow(0.0)
           << boundaryRow(10.0)
           << dataRow(3, 1, false)
           << boundaryRow(20.0)
           << dataRow(4, 1, false)
           << boundaryRow(25.0)
           << dataRow(5, 1, false)
           << boundaryRow(30.0)
           << dataRow(6, 1, false)
           << boundaryRow(40.0);
    QCOMPARE(ranges.size(), 15);

    TableModelIntervals intervals;
    intervals.fillFromDeviceData(ranges);
    QVERIFY(intervals.isLoadedFromDevice());

    QVector<TableViolations::ViolationCounters> counters(16);
    for (auto &c : counters)
        c = counter(404, 404);
    // The model prepends a header row, so the first configured range is index 2.
    // Give every configured range real counters; only the two below are exercised.
    for (int i : {2, 4, 8, 10, 12, 14})
        counters[i] = counter(0, 0);
    counters[2] = counter(5, 500);   // one-off excursion shorter than 10 (data row 1)
    counters[4] = counter(2, 50);    // cumulative time shorter than 100 (data row 2)

    TableModelViolations violations(&intervals);
    violations.fillFromModel(counters);
    QVERIFY(violations.hasViolationData());
    QVERIFY(!violations.hasCriticalViolation()); // inside both allowances

    // A long TOTAL time does not matter for a one-off range (only violationMinutes).
    counters[2] = counter(5, 5000);
    violations.fillFromModel(counters);
    QVERIFY(!violations.hasCriticalViolation());

    // Exceeding the one-off allowance does.
    counters[2] = counter(11, 5000);
    violations.fillFromModel(counters);
    QVERIFY(violations.hasCriticalViolation());

    // But 11 minutes in a CUMULATIVE range with a 100-minute allowance is fine.
    counters[2] = counter(5, 5000);
    counters[4] = counter(2, 99);
    violations.fillFromModel(counters);
    QVERIFY(!violations.hasCriticalViolation());
    counters[4] = counter(2, 101);
    violations.fillFromModel(counters);
    QVERIFY(violations.hasCriticalViolation());
}

void TestViolationTable::unreadTableIsNotAVerdict()
{
    TableModelIntervals intervals;
    intervals.fillWithPresetValues(0);
    QVERIFY(!intervals.isLoadedFromDevice());

    QVector<TableViolations::ViolationCounters> counters(16);
    for (auto &c : counters)
        c = counter(404, 404);
    counters[1] = counter(999, 999);

    TableModelViolations violations(&intervals);
    violations.fillFromModel(counters);
    QVERIFY(!violations.hasViolationData()); // no device table -> no verdict at all
}

QTEST_GUILESS_MAIN(TestViolationTable)
#include "test_violation_table.moc"
