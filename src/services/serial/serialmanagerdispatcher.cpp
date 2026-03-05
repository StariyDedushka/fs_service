#include "serialmanagerdispatcher.h"

SerialManagerDispatcher::SerialManagerDispatcher(QObject* parent)
    : QObject(parent)
{
}

void SerialManagerDispatcher::registerManager(const QString& managerId, ISerialManager* manager)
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

ISerialManager* SerialManagerDispatcher::getManager(const QString& managerId)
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
    Logger::logInfo(QString("Current manager id is ").arg(managerId).toStdString());
}

QStringList SerialManagerDispatcher::availableManagers() const
{
    return m_managers.keys();
}

ISerialManager* SerialManagerDispatcher::activeManager() const
{
    return m_activeManager;
}

QString SerialManagerDispatcher::activeManagerType() const
{
    return m_activeManagerId;
}

// QString SerialManagerDispatcher::detectManagerType() const
// {

//     Logger::logInfo("Trying to detect an active manager...");
//     if (!m_managers.isEmpty()) {
//         for(int i = 0; i < m_managers.size(); i++) {
//             QVector<ISerialManager*> mgrs = m_managers.values();
//             connect(mgrs.at(i), &ISerialManager::deviceFound, this, &SerialManagerDispatcher::setActiveManager);
//             mgrs.at(i)->auto_search_com_ports();
//             Logger::logInfo("Setting an active manager: " + m_activeManagerId.toStdString());
//             return m_activeManagerId;
//         }
//     }


//     return QString();
// }
// serialmanagerfactory.cpp

ISerialManager* SerialManagerDispatcher::detectActiveManager()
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
        ISerialManager* mgr = m_managers[id];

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

void SerialManagerDispatcher::downloadData(int attemptsDone) {
    const int maxAttempts = 3;
    if(attempt >= maxAttempts) {
        Logger::logWarning("Attempted to download data 3 times, quitting");
        attempt = 0;
        if(m_activeManager)
            m_activeManager->closeSerialPort();
        return;
    }

    if(m_activeManager) {
        m_activeManager->updateData();
        attempt = 0;
    } else {
        attempt++;
        startDetection();
        downloadData();
    }
}
