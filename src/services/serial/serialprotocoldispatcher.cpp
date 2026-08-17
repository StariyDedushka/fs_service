// serialmanagerdispatcher.cpp
#include "serialprotocoldispatcher.h"
#include <QTimer>

SerialProtocolDispatcher::SerialProtocolDispatcher(SerialManager *manager,
                                                   Si3kRangeTableHandler *si3kTableHandler,
                                                   UnifiedInfoStorage *storage,
                                                   QObject *parent)
    : QObject(parent)
    , m_manager(manager)
    , m_si3kTableHandler(si3kTableHandler)
    , m_storage(storage)
{
    Q_ASSERT(m_manager != nullptr);
    connectManagerSignals();
}

void SerialProtocolDispatcher::registerProtocolFactory(
    const QString &type,
    std::function<std::unique_ptr<AbstractSerialProtocol>()> factory)
{
    if (!factory || m_protocolFactories.contains(type))
        return;

    m_protocolFactories[type] = factory;
    m_protocolTypes.append(type);
    emit availableProtocolsChanged();
}

std::unique_ptr<AbstractSerialProtocol> SerialProtocolDispatcher::createProtocol(const QString &type)
{
    auto it = m_protocolFactories.find(type);
    if (it != m_protocolFactories.end() && it.value())
        return it.value()();
    return nullptr;
}

void SerialProtocolDispatcher::setActiveProtocol(const QString &type)
{
    if (!m_protocolFactories.contains(type) || m_activeProtocol == type)
        return;


    auto protocol = createProtocol(type);
    if (!protocol)
        return;

    // blocking queued connection is required to eliminate possible race conditions
    QMetaObject::invokeMethod(m_manager, [this, p = std::move(protocol)]() mutable {
        m_manager->setProtocol(std::move(p));
    }, Qt::BlockingQueuedConnection);

    m_activeProtocol = type;
    emit activeProtocolChanged(m_activeProtocol);
}

void SerialProtocolDispatcher::searchWithAllProtocols()
{
    if (m_isSearching)
        return;

    m_pendingProtocols = m_protocolTypes;
    // multithreading guard
    m_isSearching = true;
    searchNextProtocol();
}

void SerialProtocolDispatcher::searchNextProtocol()
{
    if (m_pendingProtocols.isEmpty()) {
        m_isSearching = false;
        emit failedToConnect();
        return;
    }

    const QString type = m_pendingProtocols.takeFirst();
    setActiveProtocol(type);
    connectWithRecovery();

}

void SerialProtocolDispatcher::connectWithRecovery() {
    // garbage recovery is currently unsupported hence the commented code
    QTimer::singleShot(150, this, [this]() {
        bool found = QMetaObject::invokeMethod(m_manager, [this]() {
            m_manager->autoSearchComPorts();
        }, Qt::QueuedConnection);
        if(!found) {
            // bool recovered = m_manager->tryRecoverFromSpeedConflict();
            // if(!recovered) {
            //     emit failedToConnect();
            //     return;
            // }
            emit failedToConnect();
        }
    });

}

void SerialProtocolDispatcher::connectToDevice()
{
    if (m_activeProtocol.isEmpty())
        searchWithAllProtocols();
    else
        connectWithRecovery();
}

void SerialProtocolDispatcher::closeActivePort()
{
    QMetaObject::invokeMethod(m_manager, [this]() {
        m_manager->closeSerialPort();
    }, Qt::QueuedConnection);
}

// download si3k's specific table data before the primary device data
void SerialProtocolDispatcher::preloadTableData() {
    Logger::logInfo("Calling range table handler data download from dispatcher...");
    QMetaObject::invokeMethod(m_manager, [this]() {
        m_si3kTableHandler->readRangeTable();
    }, Qt::QueuedConnection);
}

void SerialProtocolDispatcher::writeDataToTable() {
    Logger::logInfo("Calling range table handler data write from dispatcher...");
    QMetaObject::invokeMethod(m_manager, [this]() {
        m_si3kTableHandler->writeRangeTable(m_storage->getPreset());
    }, Qt::QueuedConnection);
}

void SerialProtocolDispatcher::readViolationCounters() {
    Logger::logInfo("Calling violations table handler data download from dispatcher...");
    QMetaObject::invokeMethod(m_si3kTableHandler, [this]() {
        m_si3kTableHandler->readViolationCounters();
    }, Qt::QueuedConnection);
}

void SerialProtocolDispatcher::downloadData()
{
    if (!m_manager->isConnected()) {
        connectToDevice();
        return;
    }
    QMetaObject::invokeMethod(m_manager, [this]() {
        m_manager->updateAllData();
    }, Qt::QueuedConnection);
}

void SerialProtocolDispatcher::onDeviceFound(const QString &deviceType, const QString& port)
{
    m_isSearching = false;
    m_activePort = port;
    emit activePortChanged(port);
    if(!m_manager->isConnected()) {
        QMetaObject::invokeMethod(m_manager, [=] {
            m_manager->setPortOpen(port);
        }, Qt::QueuedConnection);
    }

    QMetaObject::invokeMethod(m_manager, [this]() {
        m_manager->readTempHumid();
    }, Qt::QueuedConnection);

    QMetaObject::invokeMethod(m_manager, [this] {
            m_manager->readDateTimeFromDevice();
        }, Qt::QueuedConnection);

    emit deviceFound(deviceType);
}


void SerialProtocolDispatcher::onDisconnected()
{
    emit disconnected();
    m_storage->setDeviceState(Device::NOP, m_storage->getDeviceState());
    m_storage->setModelDevice(" ");
}

void SerialProtocolDispatcher::onFailedToConnect()
{
    if (m_isSearching)
        searchNextProtocol();
    else {
        emit failedToConnect();
        m_storage->setDeviceState(Device::NOP, m_storage->getDeviceState());
        m_storage->setModelDevice(" ");
    }
}

void SerialProtocolDispatcher::connectManagerSignals()
{
    connect(m_manager, &SerialManager::deviceFound,
            this, &SerialProtocolDispatcher::onDeviceFound,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::disconnected,
            this, &SerialProtocolDispatcher::onDisconnected,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::failedToConnect,
            this, &SerialProtocolDispatcher::onFailedToConnect,
            Qt::QueuedConnection);

    connect(m_manager, &SerialManager::serialNumberReadFinished,
            this, &SerialProtocolDispatcher::serialNumberReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::firmwareVersionReadFinished,
            this, &SerialProtocolDispatcher::firmwareVersionReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::controlRangeReadFinished,
            this, &SerialProtocolDispatcher::controlRangeReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::logDataReady,
            this, &SerialProtocolDispatcher::logDataReady,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::logsReadFinished,
            this, &SerialProtocolDispatcher::logsReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::timezoneReadFinished,
            this, &SerialProtocolDispatcher::timezoneReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::inspectionDatesReadFinished,
            this, &SerialProtocolDispatcher::inspectionDatesReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::startDelayReadFinished,
            this, &SerialProtocolDispatcher::startDelayReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::intervalReadFinished,
            this, &SerialProtocolDispatcher::intervalReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::dateTimeReadFinished,
            this, &SerialProtocolDispatcher::dateTimeReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::allControlRangesReadFinished,
            this, &SerialProtocolDispatcher::allControlRangesReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::readingFinished,
            this, &SerialProtocolDispatcher::readingFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::readingStarted,
            this, &SerialProtocolDispatcher::readingStarted,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::settingsWriteFinished,
            this, &SerialProtocolDispatcher::settingsWriteFinished,
            Qt::QueuedConnection);

    connect(m_si3kTableHandler, &Si3kRangeTableHandler::rangeTableReadFinished,
            this, &SerialProtocolDispatcher::rangeTableReadFinished,
            Qt::QueuedConnection);
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::rangeTableWriteFinished,
            this, &SerialProtocolDispatcher::rangeTableWriteFinished,
            Qt::QueuedConnection);
    connect(m_si3kTableHandler, &Si3kRangeTableHandler::violationCountersReadFinished,
            this, &SerialProtocolDispatcher::violationCountersReady);
}