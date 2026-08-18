// si3ktablegateway.cpp
#include "si3ktablegateway.h"
#include "logging.h"

Si3kTableGateway::Si3kTableGateway(Si3kRangeTableHandler *handler, QObject *parent)
    : QObject(parent)
    , m_handler(handler)
{
    Q_ASSERT(m_handler);
}

void Si3kTableGateway::preloadTableData()
{
    Logger::logInfo("Calling range table handler data download from gateway...");
    QMetaObject::invokeMethod(m_handler, [this]() {
        m_handler->readRangeTable();
    }, Qt::QueuedConnection);
}

void Si3kTableGateway::writeDataToTable(const QVector<TableIntervals::RangeTableEntry> &preset)
{
    Logger::logInfo("Calling range table handler data write from gateway...");
    QMetaObject::invokeMethod(m_handler, [this, preset]() {
        m_handler->writeRangeTable(preset);
    }, Qt::QueuedConnection);
}

void Si3kTableGateway::readViolationCounters()
{
    Logger::logInfo("Calling violations table handler data download from gateway...");
    QMetaObject::invokeMethod(m_handler, [this]() {
        m_handler->readViolationCounters();
    }, Qt::QueuedConnection);
}
