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

    Q_INVOKABLE void readRangeTable();
    void writeRangeTable(const QVector<TableIntervals::RangeTableEntry> &table);
    Q_INVOKABLE void readViolationCounters();

signals:
    void rangeTableReadFinished(const QVector<TableIntervals::RangeTableEntry> &table);
    void rangeTableWriteFinished();
    void violationCountersReadFinished(const QVector<TableViolations::ViolationCounters> &counters);

private:
    SerialManager *m_manager = nullptr;
};

#endif // SI3KRANGETABLEHANDLER_H