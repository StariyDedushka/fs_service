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

        // Если это первый менеджер, устанавливаем его как активный
        if (m_managers.size() == 1) {
            setActiveManager(managerId);
        }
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

ISerialManager* SerialManagerFactory::detectActiveManager()
{
    QString detectedType = detectManagerType();

    if (!detectedType.isEmpty() && m_managers.contains(detectedType)) {
        setActiveManager(detectedType);
        return m_activeManager;
    }

    return nullptr;
}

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

QString SerialManagerFactory::detectManagerType() const
{
    // Здесь реализуется логика автоматического определения
    // Например:
    // 1. Проверка подключенного оборудования
    // 2. Чтение конфигурации
    // 3. Анализ предыдущих подключений

    // Временная реализация - возвращаем первый доступный менеджер
    if (!m_managers.isEmpty()) {
        return m_managers.find("si3k").key();
    }

    return QString();
}
