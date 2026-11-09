// serialmanagerdispatcher.cpp
#include "serialprotocoldispatcher.h"
#include <QTimer>
#include "logging.h"

SerialProtocolDispatcher::SerialProtocolDispatcher(SerialManager *manager,
                                                   QObject *parent)
    : QObject(parent)
    , m_manager(manager)
{
    Q_ASSERT(m_manager != nullptr);
    // One-time wiring, deliberately NOT inside startPollTimer(): that function runs
    // again on every resume after the service program closes (main.cpp's
    // serviceProgramClosed handler), so a connect() living there added one more
    // duplicate timeout->connectToDevice connection per resume cycle -- two scan
    // attempts per tick after one cycle, three after two, each of them re-opening
    // every COM port. Same accumulating-wiring bug already fixed the same way in the
    // GUI's SerialManager (src/services/serial/serialmanager.cpp, "One-time wiring,
    // not inside setupPollTimer()").
    m_pollTimer.setInterval(2 * 1000);
    connect(&m_pollTimer, &QTimer::timeout, this, &SerialProtocolDispatcher::connectToDevice);
    startPollTimer();
    connect(manager, &SerialManager::deviceFound, this, &SerialProtocolDispatcher::onDeviceFound);
    connect(manager, &SerialManager::failedToConnect, this, &SerialProtocolDispatcher::onFailedToConnect);
}

SerialProtocolDispatcher::~SerialProtocolDispatcher() {
    delete m_manager;
}

void SerialProtocolDispatcher::startPollTimer() {
    m_pollTimer.start();
    // Once per scanning session (startup, and each resume after the service program
    // closes) -- deliberately NOT once per 2-second scan attempt. A scan that finds
    // nothing is the normal state of an idle daemon: logging its result produced
    // ~43 000 "scan finished, no device found" lines a day, flooded daemon_logs.txt
    // and overflowed the rotating sink. See docs/claude/logging.md.
    Logger::logInfo("Daemon: scan started");
}

void SerialProtocolDispatcher::stopPollTimer() {
    m_pollTimer.stop();
}

void SerialProtocolDispatcher::registerProtocolFactory(
    const QString &type,
    std::function<std::unique_ptr<AbstractSerialProtocol>()> factory)
{
    if (!factory || m_protocolFactories.contains(type))
        return;

    m_protocolFactories[type] = factory;
    m_protocolTypes.append(type);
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
    }, Qt::QueuedConnection);

    m_activeProtocol = type;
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
            return;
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


void SerialProtocolDispatcher::onDeviceFound(const QString &deviceType, const QString& port)
{
    m_isSearching = false;
    emit deviceFound(deviceType, port);
}


void SerialProtocolDispatcher::onFailedToConnect()
{
    if (m_isSearching)
        searchNextProtocol();
    else {
        emit failedToConnect();
    }
}
