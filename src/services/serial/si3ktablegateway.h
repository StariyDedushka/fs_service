// si3ktablegateway.h
#ifndef SI3KTABLEGATEWAY_H
#define SI3KTABLEGATEWAY_H

#include <QObject>
#include <QtQml/QtQml>
#include "data_structures.h"
#include "si3ktablehandler.h"

/**
 * @brief Safely marshals si3k range-table/violation-counter operation triggers from
 * QML (main thread) to Si3kRangeTableHandler (worker thread).
 *
 * Split out of SerialProtocolDispatcher, which used to forward these as a side effect
 * of also holding a Si3kRangeTableHandler pointer — unrelated to that class's actual
 * job (protocol discovery/selection). This class has no state of its own; the data
 * these operations produce is owned by TableModelIntervals/TableModelViolations and
 * reaches them via Si3kRangeTableHandler's own signals, wired directly in
 * ApplicationContext.
 * @see SerialProtocolDispatcher
 */
class Si3kTableGateway : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Si3kTableGateway(Si3kRangeTableHandler *handler, QObject *parent = nullptr);

    Q_INVOKABLE void preloadTableData();
    Q_INVOKABLE void writeDataToTable(const QVector<TableIntervals::RangeTableEntry> &preset);
    Q_INVOKABLE void readViolationCounters();

private:
    Si3kRangeTableHandler *m_handler = nullptr;
};

#endif // SI3KTABLEGATEWAY_H
