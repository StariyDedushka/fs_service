// serialmanagerdispatcher.cpp
#include "serialprotocoldispatcher.h"
#include <QTimer>

SerialProtocolDispatcher::SerialProtocolDispatcher(SerialManager *manager, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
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
    m_isSearching = true;

    // One worker-thread call does the entire scan: every available port, every
    // registered protocol tried against each port that opens, with baud-mismatch
    // recovery attempted only where a port actually responded but didn't match --
    // see SerialManager::autoSearchAllProtocols(). Replaces the old approach of
    // this class re-triggering itself once per protocol (searchNextProtocol(), via
    // onFailedToConnect()) after each full port scan failed, which scanned the same
    // port list from scratch three times over.
    QMetaObject::invokeMethod(m_manager, [this, factories = m_protocolFactories]() {
        m_manager->autoSearchAllProtocols(factories);
    }, Qt::QueuedConnection);
}

void SerialProtocolDispatcher::connectWithRecovery() {
    QTimer::singleShot(150, this, [this]() {
        QMetaObject::invokeMethod(m_manager, [this]() {
            m_manager->autoSearchComPorts();
        }, Qt::QueuedConnection);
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

void SerialProtocolDispatcher::downloadData()
{
    if (!m_connected) {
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
    m_connected = true;
    emit connected();
    // Correct for both paths that lead here: the multi-protocol search (which no
    // longer calls setActiveProtocol() during the scan itself -- protocol-switching
    // now happens entirely worker-side, see searchWithAllProtocols()) and the
    // reconnect-to-a-known-protocol path (where it's already correct, but setting
    // it again from deviceType is harmless and one less thing to keep in sync).
    if (m_activeProtocol != deviceType) {
        m_activeProtocol = deviceType;
        emit activeProtocolChanged(m_activeProtocol);
    }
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
    m_connected = false;
    emit disconnected();
}

void SerialProtocolDispatcher::onFailedToConnect()
{
    // No more per-protocol retry here -- autoSearchAllProtocols() already tried
    // every registered protocol against every port before giving up and emitting
    // this. Covers both that path and the single-protocol reconnect path
    // identically now.
    m_isSearching = false;
    m_connected = false;
    emit failedToConnect();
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
    connect(m_manager, &SerialManager::readingFinished,
            this, &SerialProtocolDispatcher::readingFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::readingStarted,
            this, &SerialProtocolDispatcher::readingStarted,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::logsReadFinished,
            this, &SerialProtocolDispatcher::logsReadFinished,
            Qt::QueuedConnection);
    connect(m_manager, &SerialManager::logsReadFailed,
            this, &SerialProtocolDispatcher::logsReadFailed,
            Qt::QueuedConnection);
}
