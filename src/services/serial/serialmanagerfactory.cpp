#include "serialmanagerfactory.h"

SerialManagerFactory::SerialManagerFactory(QObject* parent)
    : QObject(parent)
{
}

void SerialManagerFactory::registerManager(const QString& managerId, ISerialManager* manager)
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

void SerialManagerFactory::unregisterManager(const QString& managerId)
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

ISerialManager* SerialManagerFactory::getManager(const QString& managerId)
{
    return m_managers.value(managerId, nullptr);
}

// ISerialManager* SerialManagerFactory::detectActiveManager()
// {
//     QString detectedType = detectManagerType();

//     if (!detectedType.isEmpty() && m_managers.contains(detectedType)) {
//         setActiveManager(detectedType);
//         return m_activeManager;
//     }

//     return nullptr;
// }

void SerialManagerFactory::setActiveManager(const QString& managerId)
{
    if (m_managers.contains(managerId) && m_activeManagerId != managerId) {
        m_activeManagerId = managerId;
        m_activeManager = m_managers[managerId];
        emit activeManagerChanged();
    }
}

QStringList SerialManagerFactory::availableManagers() const
{
    return m_managers.keys();
}

ISerialManager* SerialManagerFactory::activeManager() const
{
    return m_activeManager;
}

QString SerialManagerFactory::activeManagerType() const
{
    return m_activeManagerId;
}

// QString SerialManagerFactory::detectManagerType() const
// {

//     Logger::logInfo("Trying to detect an active manager...");
//     if (!m_managers.isEmpty()) {
//         for(int i = 0; i < m_managers.size(); i++) {
//             QVector<ISerialManager*> mgrs = m_managers.values();
//             connect(mgrs.at(i), &ISerialManager::deviceFound, this, &SerialManagerFactory::setActiveManager);
//             mgrs.at(i)->auto_search_com_ports();
//             Logger::logInfo("Setting an active manager: " + m_activeManagerId.toStdString());
//             return m_activeManagerId;
//         }
//     }


//     return QString();
// }
// serialmanagerfactory.cpp

ISerialManager* SerialManagerFactory::detectActiveManager()
{
    if (m_managers.isEmpty())
        return nullptr;

    startDetection();
    return nullptr; // результат придёт асинхронно через activeManagerChanged()
}

void SerialManagerFactory::startDetection()
{
    Logger::logInfo("Trying to detect an active manager...");

    const QList<QString> ids = m_managers.keys();
    for (const QString& id : ids) {
        ISerialManager* mgr = m_managers[id];

        // Однократный коннект — отключится сам после первого срабатывания
        connect(mgr, &ISerialManager::deviceFound, this,
                [this, id](const QString&) {
                    // Отключаем сигналы поиска у всех менеджеров
                    for (auto* m : m_managers)
                        disconnect(m, &ISerialManager::deviceFound, this, nullptr);

                    setActiveManager(id);
                    Logger::logInfo("Active manager set: " + id.toStdString());
                },
                Qt::SingleShotConnection  // Qt6.x: автоматически отключается после первого срабатывания
                );

        mgr->auto_search_com_ports();
    }
}

