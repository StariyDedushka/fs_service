// Si3kRangeTableHandler.cpp
#include "si3ktablehandler.h"

Si3kRangeTableHandler::Si3kRangeTableHandler(SerialManager *manager, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
{
}

void Si3kRangeTableHandler::readRangeTable()
{
    auto *proto = dynamic_cast<ProtocolSi3k*>(m_manager->protocol());
    if (!proto) {
        Logger::logInfo("Range table not supported by current protocol");
        return;
    }

    QByteArray tempCmds = proto->buildReadRangeTableTempsCommand();
    QByteArray timeCmds = proto->buildReadRangeTableTimesCommand();
    QByteArray typeCmd  = proto->buildReadRangeTableTypeCommand();

    QByteArray tempData = m_manager->requestData(tempCmds, 80, 6000);
    QByteArray timeData = m_manager->requestData(timeCmds, 80, 6000);
    QByteArray typeResp = m_manager->requestData(typeCmd, 100, 2000);

    if (tempData.size() < 12 || timeData.size() < 12 || typeResp.isEmpty()) {
        Logger::logError("Failed to read range table data");
        return;
    }

    uint8_t typeByte = static_cast<uint8_t>(typeResp[0]);
    auto table = proto->parseRangeTable(tempData, timeData, typeByte);

    Logger::logInfo(QString("Range table read: %1 entries").arg(table.size()));
    emit rangeTableReadFinished(table);
}

void Si3kRangeTableHandler::writeRangeTable(const QVector<TableIntervals::RangeTableEntry> &table)
{
    auto *proto = dynamic_cast<ProtocolSi3k*>(m_manager->protocol());
    if (!proto) {
        Logger::logInfo("Range table not supported by current protocol");
        return;
    }

    QByteArray commands = proto->buildWriteRangeTableCommand(table);
    m_manager->sendCommands(commands);

    Logger::logInfo("Range table written successfully");
    emit rangeTableWriteFinished();
}

void Si3kRangeTableHandler::readViolationCounters()
{
    auto *proto = dynamic_cast<ProtocolSi3k*>(m_manager->protocol());
    if (!proto) {
        Logger::logInfo("Violation counters not supported by current protocol");
        return;
    }

    QByteArray violationCmds = proto->buildReadViolationCountersCommand();
    QByteArray totalTimeCmd  = proto->buildReadTotalTimeCommand();

    QByteArray violationData = m_manager->requestData(violationCmds, 80, 6000);
    QByteArray totalTimeData = m_manager->requestData(totalTimeCmd, 100, 3000);

    if (violationData.size() < 12 || totalTimeData.size() < 12) {
        Logger::logError("Failed to read violation counters");
        return;
    }

    auto counters = proto->parseViolationCounters(violationData, totalTimeData);

    Logger::logInfo(QString("Violation counters read: %1 entries").arg(counters.size()));
    emit violationCountersReadFinished(counters);
}