#include "deviceinfofactory.h"

DeviceInfoFactory::DeviceInfoFactory(SerialManagerFactory* factory, QObject* parent)
    : QObject(parent)
    , m_factory(factory)
{
    connect(m_factory, &SerialManagerFactory::activeManagerChanged, this, &DeviceInfoFactory::onActiveManagerChanged);
}

void DeviceInfoFactory::registerStorage(const QString& storageId, IInfoStorage* storage)
{
    if (!storage || storageId.isEmpty()) {
        return;
    }

    if (!m_storages.contains(storageId)) {
        m_storages[storageId] = storage;
        emit storageRegistered(storageId);
        emit availableStoragesChanged();

    }
}

void DeviceInfoFactory::unregisterStorage(const QString& storageId)
{
    if (m_storages.contains(storageId)) {
        if (m_activeStorageId == storageId) {
            m_activeStorage = nullptr;
            m_activeStorageId.clear();

            if (!m_storages.isEmpty()) {
                auto it = m_storages.begin();
                if (it.key() != storageId) {
                    setActiveStorage(it.key());
                } else if (m_storages.size() > 1) {
                    ++it;
                    setActiveStorage(it.key());
                }
            }
        }

        m_storages.remove(storageId);
        emit storageUnregistered(storageId);
        emit availableStoragesChanged();

        // Если больше нет менеджеров
        if (m_storages.isEmpty()) {
            emit activeStorageChanged();
        }
    }
}

IInfoStorage* DeviceInfoFactory::getStorage(const QString& storageId)
{
    return m_storages.value(storageId, nullptr);
}

void DeviceInfoFactory::setActiveStorage(const QString& storageId)
{
    if (m_storages.contains(storageId) && m_activeStorageId != storageId) {
        m_activeStorageId = storageId;
        m_activeStorage = m_storages[storageId];
        emit activeStorageChanged();
    }
}

QStringList DeviceInfoFactory::availableStorages() const
{
    return m_storages.keys();
}

IInfoStorage* DeviceInfoFactory::activeStorage() const
{
    return m_activeStorage;
}

QString DeviceInfoFactory::activeStorageType() const
{
    return m_activeStorageId;
}

void DeviceInfoFactory::onActiveManagerChanged() {
    setActiveStorage(m_factory->activeManagerType());
    Logger::logInfo(QString("Active storage type changed to %1").arg(m_activeStorageId).toStdString());
}
