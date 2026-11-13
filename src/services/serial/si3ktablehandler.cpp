// Si3kRangeTableHandler.cpp
#include "si3ktablehandler.h"

Si3kRangeTableHandler::Si3kRangeTableHandler(SerialManager *manager, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
{
}

void Si3kRangeTableHandler::readRangeTable()
{
    emit rangeTableReadStarted();

    auto *proto = dynamic_cast<ProtocolSi3k*>(m_manager->protocol());
    if (!proto) {
        Logger::logError("Range table read: si3k protocol is not active");
        emit rangeTableReadFailed();
        return;
    }

    QByteArray tempData;
    for (int i = 0; i < 12; ++i) {
        QByteArray cmd = proto->buildReadEepromCommand(0x24 + i);
        QByteArray resp = m_manager->requestData(cmd, 200, 2000);
        if (!resp.isEmpty()) {
            tempData.append(resp.at(0));
        } else {
            Logger::logWarning(QString("No response for temp addr 0x%1").arg(0x24 + i, 0, 16));
        }
    }

    Logger::logInfo(QString("TempData size: %1").arg(tempData.size()));

    QByteArray timeData;
    for (int i = 0; i < 12; ++i) {
        QByteArray cmd = proto->buildReadEepromCommand(0x32 + i);
        QByteArray resp = m_manager->requestData(cmd, 200, 2000);
        if (!resp.isEmpty()) {
            timeData.append(resp.at(0));
        } else {
            Logger::logWarning(QString("No response for time addr 0x%1").arg(0x32 + i, 0, 16));
        }
    }

    Logger::logInfo(QString("TimeData size: %1").arg(timeData.size()));

    QByteArray typeCmd = proto->buildReadEepromCommand(0x3F);
    QByteArray typeResp = m_manager->requestData(typeCmd, 200, 2000);

    if (tempData.size() < 12 || timeData.size() < 12 || typeResp.isEmpty()) {
        Logger::logError(QString("Failed: temp=%1 time=%2 type=%3")
                             .arg(tempData.size()).arg(timeData.size()).arg(typeResp.size()));
        emit rangeTableReadFailed();
        return;
    }

    uint8_t typeByte = static_cast<uint8_t>(typeResp[0]);
    auto table = proto->parseRangeTable(tempData, timeData, typeByte);
    if (table.size() != 15) {
        Logger::logError(QString("Range table parse returned %1 rows, expected 15").arg(table.size()));
        emit rangeTableReadFailed();
        return;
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

    QVector<TableIntervals::RangeTableEntry> data;
    if (table.size() == 16) {
        data = table.mid(1);  // убрать заголовок, оставить 15 строк
    } else if (table.size() == 15) {
        data = table;
    } else {
        Logger::logError(QString("Invalid table size: %1").arg(table.size()));
        return;
    }

    QByteArray commands = proto->buildWriteRangeTableCommand(data);
    m_manager->sendCommands(commands);

    Logger::logInfo("Range table written successfully");
    emit rangeTableWriteFinished();
}

void Si3kRangeTableHandler::readViolationCounters()
{
    auto *proto = dynamic_cast<ProtocolSi3k*>(m_manager->protocol());
    if (!proto) {
        Logger::logInfo("Violation counters not supported by current protocol");
        emit violationCountersReadFailed();
        return;
    }

    // Six ranges x 2 bytes = 12 EEPROM bytes. Read them ONE BY ONE, exactly like the
    // range table: sending all 12 commands concatenated made requestData() return a
    // short/mixed response, parseViolationCounters() saw "insufficient data" and the
    // UI then showed "no violations" although nothing had been read.
    QByteArray violationData;
    const int counterBytes = 12;
    for (int i = 0; i < counterBytes; ++i) {
        QByteArray cmd = proto->buildReadEepromCommand(
            static_cast<uint8_t>(proto->getViolationCountersEepromStart() + i));
        QByteArray resp = m_manager->requestData(cmd, 200, 2000);
        if (resp.isEmpty()) {
            Logger::logError(QString("Violation counter byte %1/%2 read failed")
                                 .arg(i + 1).arg(counterBytes));
            emit violationCountersReadFailed();
            return;
        }
        violationData.append(resp.at(0));
    }

    QByteArray totalTimeData = m_manager->requestData(proto->buildReadTotalTimeCommand(), 200, 3000);
    if (totalTimeData.size() < 12) {
        Logger::logError(QString("Total-time read returned %1 bytes, expected 12")
                             .arg(totalTimeData.size()));
        emit violationCountersReadFailed();
        return;
    }

    auto counters = proto->parseViolationCounters(violationData, totalTimeData);
    if (counters.isEmpty()) {
        Logger::logError("Violation counters parse returned no entries");
        emit violationCountersReadFailed();
        return;
    }

    Logger::logInfo(QString("Violation counters read: %1 entries").arg(counters.size()));
    emit violationCountersReadFinished(counters);
}
