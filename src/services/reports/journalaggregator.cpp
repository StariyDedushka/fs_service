// journalaggregator.cpp
#include "journalaggregator.h"

#include <QDateTime>
#include <QMap>

namespace {
// Noon split, matching the reference tool's `const QTime noon(12, 0, 0)`.
constexpr int kJournalNoonHour = 12;

struct HalfAccumulator
{
    double tempSum = 0.0;
    double humidSum = 0.0;
    int count = 0;
};

struct DayAccumulator
{
    HalfAccumulator firstHalf;   // before noon  -> 08:00 row
    HalfAccumulator secondHalf;  // noon and on  -> 20:00 row
};

QString average(double sum, int count)
{
    return count > 0 ? QString::number(sum / count, 'f', 1).replace('.', ',') : QString();
}
} // namespace

QVector<JournalRow> JournalAggregator::buildRows(const ProcessedLogBatch &data, bool external)
{
    QMap<QDate, DayAccumulator> perDay;
    for (const auto &point : data) {
        const QDateTime ts = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(point.timestamp));
        DayAccumulator &day = perDay[ts.date()];
        HalfAccumulator &half = ts.time().hour() < kJournalNoonHour ? day.firstHalf : day.secondHalf;
        half.tempSum += external ? point.tempCOut : point.tempCIn;
        half.humidSum += external ? point.humidityOut : point.humidityIn;
        ++half.count;
    }

    // Only days that actually have log entries get rows (the reference tool iterates
    // its entries; it does not pad empty calendar days between them). QMap keeps them
    // in ascending date order, and each day contributes exactly two rows in the fixed
    // 08:00/20:00 order the printed form expects.
    QVector<JournalRow> rows;
    rows.reserve(perDay.size() * 2);
    for (auto it = perDay.constBegin(); it != perDay.constEnd(); ++it) {
        rows.append({it.key(), QStringLiteral("08:00"),
                     average(it->firstHalf.tempSum, it->firstHalf.count),
                     average(it->firstHalf.humidSum, it->firstHalf.count)});
        rows.append({it.key(), QStringLiteral("20:00"),
                     average(it->secondHalf.tempSum, it->secondHalf.count),
                     average(it->secondHalf.humidSum, it->secondHalf.count)});
    }
    return rows;
}
