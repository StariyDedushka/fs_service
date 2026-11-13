// Si3kRangeTableHandler.h
#ifndef SI3KRANGETABLEHANDLER_H
#define SI3KRANGETABLEHANDLER_H

#include <QObject>
#include "data_structures.h"
#include "serialmanager.h"
#include "protocolsi3k.h"

class SerialManager;

class Si3kRangeTableHandler : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Si3kRangeTableHandler(SerialManager *manager, QObject *parent = nullptr);

    void readRangeTable();
    void writeRangeTable(const QVector<TableIntervals::RangeTableEntry> &table);
    void readViolationCounters();

signals:
    void rangeTableReadStarted();
    void rangeTableReadFinished(const QVector<TableIntervals::RangeTableEntry> &table);
    // Read itself failed (no si3k protocol, missing/short EEPROM response). Separate
    // from "read succeeded and the table is valid", so the UI never shows a success
    // state for a failed read.
    void rangeTableReadFailed();
    void rangeTableWriteFinished();
    void violationCountersReadFinished(const QVector<TableViolations::ViolationCounters> &counters);
    // Distinct from violationCountersReadFinished() with an empty result: this fires
    // when the read itself didn't succeed (no/insufficient device response, or no
    // si3k protocol active), so QML can tell "checked, found nothing" apart from
    // "the check failed".
    void violationCountersReadFailed();

private:
    SerialManager *m_manager = nullptr;
};

#endif // SI3KRANGETABLEHANDLER_H