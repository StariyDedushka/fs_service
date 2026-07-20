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
    if (!proto) return;

    QByteArray tempCmds = proto->buildReadRangeTableTempsCommand();
    QByteArray tempData = m_manager->requestData(tempCmds, 60, 3000);

    QByteArray timeCmds = proto->buildReadRangeTableTimesCommand();
    QByteArray timeData = m_manager->requestData(timeCmds, 60, 3000);

    QByteArray typeCmd = proto->buildReadRangeTableTypeCommand();

    Logger::logInfo(QString("TypeCmd hex: %1").arg(QString(typeCmd.toHex(' '))));
    Logger::logInfo(QString("TypeCmd size: %1").arg(typeCmd.size()));

    QByteArray typeResp = m_manager->requestData(typeCmd, 60, 1000);

    Logger::logInfo(QString("TypeResp hex: %1").arg(QString(typeResp.toHex(' '))));
    Logger::logInfo(QString("TypeResp size: %1").arg(typeResp.size()));

    if (tempData.size() < 12 || timeData.size() < 12 || typeResp.isEmpty()) {
        Logger::logError(QString("Failed: temp=%1 time=%2 type=%3")
                             .arg(tempData.size()).arg(timeData.size()).arg(typeResp.size()));
        return;
    }

    uint8_t typeByte = static_cast<uint8_t>(typeResp[0]);
    auto table = proto->parseRangeTable(tempData, timeData, typeByte);
    Logger::logInfo(QString("Parsed table size: %1").arg(table.size()));
    for (const auto &entry : table) {
        Logger::logInfo(QString("  Entry %1: temp=%2, dur=%3, cum=%4")
                            .arg(entry.index)
                            .arg(entry.temperature)
                            .arg(entry.allowedDuration)
                            .arg(entry.isCumulative));
    }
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

    QByteArray violationData = m_manager->requestData(violationCmds, 80, 1500);
    QByteArray totalTimeData = m_manager->requestData(totalTimeCmd, 80, 1000);

    if (violationData.size() < 12 || totalTimeData.size() < 12) {
        Logger::logError("Failed to read violation counters");
        return;
    }

    auto counters = proto->parseViolationCounters(violationData, totalTimeData);

    Logger::logInfo(QString("Violation counters read: %1 entries").arg(counters.size()));
    emit violationCountersReadFinished(counters);
}
