// serialmanagerdispatcher.cpp
#include "serialmanagerdispatcher.h"
#include "serialmanager.h"
#include "abstractserialprotocol.h"
#include "abstractinfostorage.h"
#include <QTimer>

SerialManagerDispatcher::SerialManagerDispatcher(AbstractSerialManager *manager,
                                                 AbstractInfoStorage *storage,
                                                 QObject *parent)
    : QObject(parent)
    , m_manager(manager)
    , m_storage(storage)
{
    Q_ASSERT(m_manager != nullptr);

    auto *concreteManager = static_cast<SerialManager *>(m_manager);

    connect(concreteManager, &SerialManager::deviceFound,
            this, &SerialManagerDispatcher::onDeviceFound,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::connected,
            this, &SerialManagerDispatcher::onConnected,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::failedToConnect,
            this, &SerialManagerDispatcher::onFailedToConnect,
            Qt::QueuedConnection);

    connectManagerSignals();
}

void SerialManagerDispatcher::registerProtocolFactory(
    const QString &protocolType,
    std::function<std::unique_ptr<AbstractSerialProtocol>()> factory)
{
    if (!factory || m_protocolFactories.contains(protocolType))
        return;

    m_protocolFactories[protocolType] = factory;
    m_protocolTypes.append(protocolType);
    emit availableProtocolsChanged();
}

std::unique_ptr<AbstractSerialProtocol> SerialManagerDispatcher::createProtocol(const QString &type)
{
    auto it = m_protocolFactories.find(type);
    if (it != m_protocolFactories.end() && it.value())
        return it.value()();
    return nullptr;
}

void SerialManagerDispatcher::setActiveProtocol(const QString &protocolType)
{
    if (!m_protocolFactories.contains(protocolType) || m_activeProtocol == protocolType)
        return;

    auto *concreteManager = static_cast<SerialManager *>(m_manager);

    auto protocol = createProtocol(protocolType);
    if (!protocol)
        return;

    QMetaObject::invokeMethod(concreteManager, [concreteManager, p = std::move(protocol)]() mutable {
        concreteManager->setProtocol(std::move(p));
    }, Qt::BlockingQueuedConnection);

    m_activeProtocol = protocolType;
    emit activeProtocolChanged(m_activeProtocol);
}

void SerialManagerDispatcher::searchWithAllProtocols()
{
    if (m_isSearching)
        return;

    m_pendingProtocols = m_protocolTypes;
    m_isSearching = true;
    searchNextProtocol();
}

void SerialManagerDispatcher::searchNextProtocol()
{
    if (m_pendingProtocols.isEmpty()) {
        m_isSearching = false;
        emit failedToConnect();
        return;
    }

    const QString protocolType = m_pendingProtocols.takeFirst();
    setActiveProtocol(protocolType);

    QTimer::singleShot(150, this, [this]() {
        QMetaObject::invokeMethod(m_manager, [this]() {
            m_manager->autoSearchComPorts();
        }, Qt::QueuedConnection);
    });
}

void SerialManagerDispatcher::connectToDevice()
{
    if (m_activeProtocol.isEmpty())
        searchWithAllProtocols();
    else
        QMetaObject::invokeMethod(m_manager, [this]() {
            m_manager->autoSearchComPorts();
        }, Qt::QueuedConnection);
}

void SerialManagerDispatcher::closeActivePort()
{
    QMetaObject::invokeMethod(m_manager, [this]() {
        m_manager->closeSerialPort();
    }, Qt::QueuedConnection);
}

void SerialManagerDispatcher::downloadData()
{
    if (!m_manager->isConnected()) {
        connectToDevice();
        return;
    }
    QMetaObject::invokeMethod(m_manager, [this]() {
        m_manager->updateAllData();
    }, Qt::QueuedConnection);
}

void SerialManagerDispatcher::onDeviceFound(const QString &deviceType)
{
    m_isSearching = false;
    emit deviceFound(deviceType);
}

void SerialManagerDispatcher::onConnected()
{
    emit connected();
}

void SerialManagerDispatcher::onFailedToConnect()
{
    if (m_isSearching)
        searchNextProtocol();
    else
        emit failedToConnect();
}

void SerialManagerDispatcher::connectManagerSignals()
{
    auto *concreteManager = static_cast<SerialManager *>(m_manager);

    connect(concreteManager, &SerialManager::serialNumberReadFinished,
            this, &SerialManagerDispatcher::serialNumberReadFinished,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::firmwareVersionReadFinished,
            this, &SerialManagerDispatcher::firmwareVersionReadFinished,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::controlRangeReadFinished,
            this, &SerialManagerDispatcher::controlRangeReadFinished,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::logDataReady,
            this, &SerialManagerDispatcher::logDataReady,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::logsReadFinished,
            this, &SerialManagerDispatcher::logsReadFinished,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::timezoneReadFinished,
            this, &SerialManagerDispatcher::timezoneReadFinished,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::inspectionsReadFinished,
            this, &SerialManagerDispatcher::inspectionsReadFinished,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::startDelayReadFinished,
            this, &SerialManagerDispatcher::startDelayReadFinished,
            Qt::QueuedConnection);
    connect(concreteManager, &SerialManager::intervalReadFinished,
            this, &SerialManagerDispatcher::intervalReadFinished,
            Qt::QueuedConnection);
}