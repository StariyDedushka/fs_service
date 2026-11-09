// journalaggregator.h
#ifndef JOURNALAGGREGATOR_H
#define JOURNALAGGREGATOR_H

#include <QDate>
#include <QString>
#include <QVector>

#include "data_structures.h"

// One printed row of the twice-daily "Журнал регистрации" table.
struct JournalRow
{
    QDate date;
    QString time;  // "08:00" / "20:00" (only the order the printed form expects)
    QString temp;  // formatted mean, empty when that half has no entries
    QString humid;
};

// Builds the journal rows exactly like the customer's reference tool
// (FSTool, Journal::calculateRangeOfEachDay): each calendar day is split at 12:00,
// entries before noon belong to the 08:00 row and entries from noon on to the 20:00
// row, and each cell holds the arithmetic MEAN of its half; a half with no entries
// is left blank. `external` selects the external sensor's columns (tempCOut/
// humidityOut instead of tempCIn/humidityIn).
//
// Kept as a pure function (no QPainter, no I/O, no device state) so the rule can be
// unit-tested directly -- it is what the customer complained about (R4/R10/R12).
namespace JournalAggregator {
QVector<JournalRow> buildRows(const ProcessedLogBatch &data, bool external);
}

#endif // JOURNALAGGREGATOR_H
