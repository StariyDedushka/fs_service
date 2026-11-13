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

signals:
    // Forwarded from Si3kRangeTableHandler -- QML needs explicit started/finished/
    // failed events to show a loading indicator and a success/error state instead of
    // silently guessing from the table model resetting.
    void rangeTableReadStarted();
    void rangeTableReadFinished(int rows);
    void rangeTableReadFailed();
    // Forwarded from Si3kRangeTableHandler::violationCountersReadFailed() -- QML
    // only has access to this gateway (the handler itself lives worker-thread-side
    // and isn't a context property), so the failure needs a hop through here same as
    // every other cross-thread signal in this class already implicitly does via
    // ApplicationContext's wiring.
    void violationCountersReadFailed();
    // Forwarded from Si3kRangeTableHandler::violationCountersReadFinished(), reduced
    // to just the count -- QML needs to know a *result* (not just a click) arrived,
    // to tell "check completed with 0 entries" apart from "check hasn't finished
    // yet" (both look identical if you only look at the table's own row count,
    // since it's 0 in both cases until a result actually arrives).
    void violationCountersReadFinished(int count);

private:
    Si3kRangeTableHandler *m_handler = nullptr;
};

#endif // SI3KTABLEGATEWAY_H
