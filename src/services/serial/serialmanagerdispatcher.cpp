#include "serialmanagerdispatcher.h"

SerialManagerDispatcher::SerialManagerDispatcher(QObject* parent)
    : QObject(parent)
{
}

void SerialManagerDispatcher::registerManager(const QString& managerId, AbstractSerialManager* manager)
{
    if (!manager || managerId.isEmpty()) {
        return;
    }

    if (!m_managers.contains(managerId)) {
        m_managers[managerId] = manager;
        emit managerRegistered(managerId);
        emit availableManagersChanged();
    }
}

void SerialManagerDispatcher::unregisterManager(const QString& managerId)
{
    if (m_managers.contains(managerId)) {
        // Если удаляется активный менеджер, выбираем другой
        if (m_activeManagerId == managerId) {
            m_activeManager = nullptr;
            m_activeManagerId.clear();

            // Выбираем первый доступный менеджер
            if (!m_managers.isEmpty()) {
                auto it = m_managers.begin();
                if (it.key() != managerId) {
                    setActiveManager(it.key());
                } else if (m_managers.size() > 1) {
                    ++it;
                    setActiveManager(it.key());
                }
            }
        }

        m_managers.remove(managerId);
        emit managerUnregistered(managerId);
        emit availableManagersChanged();

        // Если больше нет менеджеров
        if (m_managers.isEmpty()) {
            emit activeManagerChanged();
        }
    }
}

AbstractSerialManager* SerialManagerDispatcher::getManager(const QString& managerId)
{
    return m_managers.value(managerId, nullptr);
}

void SerialManagerDispatcher::setActiveManager(const QString& managerId)
{
    if (m_managers.contains(managerId) && m_activeManagerId != managerId) {
        m_activeManagerId = managerId;
        m_activeManager = m_managers[managerId];
        emit activeManagerChanged();
    }
    Logger::logInfo(QString("Current manager id is %1").arg(managerId).toStdString());
}

QStringList SerialManagerDispatcher::availableManagers() const
{
    return m_managers.keys();
}

AbstractSerialManager* SerialManagerDispatcher::activeManager() const
{
    return m_activeManager;
}

QString SerialManagerDispatcher::activeManagerType() const
{
    return m_activeManagerId;
}

AbstractSerialManager* SerialManagerDispatcher::detectActiveManager()
{
    if (m_managers.isEmpty())
        return nullptr;

    startDetection();
    return nullptr; // результат придёт асинхронно через activeManagerChanged()
}

void SerialManagerDispatcher::startDetection()
{
    const QList<QString> ids = m_managers.keys();
    for (const QString& id : ids) {
        AbstractSerialManager* mgr = m_managers[id];

        // Устанавливаем активный менеджер до поиска — если найдёт устройство,
        // хранилище уже будет готово
        setActiveManager(id);

        if (mgr->auto_search_com_ports()) {
            // Устройство найдено — менеджер уже активен, выходим
            return;
        }

        // Не нашли — сбрасываем и пробуем следующий
        m_activeManagerId.clear();
        m_activeManager = nullptr;
    }
}

void SerialManagerDispatcher::downloadData() {
        if (!m_activeManager) {
            // Ищем устройство в потоке менеджеров
            for (const QString& id : m_managers.keys()) {
                AbstractSerialManager* mgr = m_managers[id];
                setActiveManager(id);
                bool found = false;
                QMetaObject::invokeMethod(mgr, [mgr, id, this, &found]() {
                    found = mgr->auto_search_com_ports();
                }, Qt::BlockingQueuedConnection);
                if (found) break;
                m_activeManagerId.clear();
                m_activeManager = nullptr;
            }
        }

        if (m_activeManager) {
            QMetaObject::invokeMethod(m_activeManager, &AbstractSerialManager::updateData,
                                      Qt::QueuedConnection);
        }
}

<<<<<<< HEAD
<<<<<<< HEAD
// void SerialManagerDispatcher::connectToDevice() {
//     if (m_activeManager) return;

//     m_pendingIds = m_managers.keys();
//     tryNextManager();
// }

// void SerialManagerDispatcher::tryNextManager() {
//     if (m_pendingIds.isEmpty()) return;
//     const QString id = m_pendingIds.takeFirst();
//     ISerialManager* mgr = m_managers[id];

//     // Сначала коннекты — потом setActiveManager, чтобы не было гонки
//     connect(mgr, &ISerialManager::deviceFound, this, [this, mgr]() {
//         disconnect(mgr, &ISerialManager::failedToConnect, this, nullptr);
//     }, Qt::SingleShotConnection);

//     connect(mgr, &ISerialManager::failedToConnect, this, [this, mgr]() {
//         qDebug() << "DISPATCHER lambda called";
//         disconnect(mgr, &ISerialManager::deviceFound, this, nullptr);
//         m_activeManagerId.clear();
//         m_activeManager = nullptr;
//         tryNextManager();
//     }, Qt::SingleShotConnection);


//     bool success = false;
//     qDebug() << "invoking auto_search_com_ports on" << mgr;
//     QMetaObject::invokeMethod(mgr, &ISerialManager::auto_search_com_ports,
//                               Qt::BlockingQueuedConnection, Q_RETURN_ARG(bool, success));
//     if(success)
//         setActiveManager(id);
//     else
//         setActiveManager(nullptr);
// }
// в connectToDevice запускаем поиск в потоке первого менеджера
void SerialManagerDispatcher::connectToDevice() {
    if (m_activeManager || m_searching) return;
    m_searching = true;

=======
// в connectToDevice запускаем поиск в потоке первого менеджера
void SerialManagerDispatcher::connectToDevice() {
    if (m_activeManager || m_searching) return;
    m_searching = true;

>>>>>>> dev1
    // берём поток первого менеджера
    ISerialManager* first = m_managers.first();
=======
// в connectToDevice запускаем поиск в потоке первого менеджера
void SerialManagerDispatcher::connectToDevice() {
    if (m_activeManager || m_searching) return;
    m_searching = true;

    // берём поток первого менеджера
    AbstractSerialManager* first = m_managers.first();
>>>>>>> dev1
    QThread* workerThread = first->thread();

    // создаём список для перебора
    m_pendingIds = m_managers.keys();

    // запускаем в потоке менеджера
    QMetaObject::invokeMethod(first, [this]() {
        searchNextInWorkerThread();
    }, Qt::QueuedConnection);
}

void SerialManagerDispatcher::searchNextInWorkerThread() {
    // этот метод выполняется в serialThread
    if (m_pendingIds.isEmpty()) {
        QMetaObject::invokeMethod(this, [this]() { m_searching = false; }, Qt::QueuedConnection);
        return;
    }

    const QString id = m_pendingIds.takeFirst();
    AbstractSerialManager* mgr = m_managers[id];

    bool found = mgr->auto_search_com_ports(); // синхронно в serialThread

    // возвращаемся в GUI-поток с результатом
    QMetaObject::invokeMethod(this, [this, found, id, mgr]() {
        if (found) {
            setActiveManager(id);
            emit deviceFound(id);
            m_searching = false;
        } else {
            // пробуем следующий — снова в serialThread
            if (!m_pendingIds.isEmpty()) {
<<<<<<< HEAD
                ISerialManager* next = m_managers[m_pendingIds.first()];
=======
                AbstractSerialManager* next = m_managers[m_pendingIds.first()];
>>>>>>> dev1
                QMetaObject::invokeMethod(next, [this]() {
                    searchNextInWorkerThread();
                }, Qt::QueuedConnection);
            } else {
                m_searching = false;
<<<<<<< HEAD
<<<<<<< HEAD
=======
                emit failedToConnect();
>>>>>>> dev1
=======
                emit failedToConnect();
>>>>>>> dev1
            }
        }
    }, Qt::QueuedConnection);
}

void SerialManagerDispatcher::closeActivePort() {
    if(m_activeManager) {
        m_activeManager->closeSerialPort();
        m_activeManagerId.clear();
        m_activeManager = nullptr;
    }
}
