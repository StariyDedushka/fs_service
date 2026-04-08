#include "deviceinfodispatcher.h"

DeviceInfoDispatcher::DeviceInfoDispatcher(SerialManagerDispatcher* factory, QObject* parent)
    : QObject(parent)
    , m_factory(factory)
{
    connect(m_factory, &SerialManagerDispatcher::activeManagerChanged, this, &DeviceInfoDispatcher::onActiveManagerChanged);
}

void DeviceInfoDispatcher::registerStorage(const QString& storageId, AbstractInfoStorage* storage)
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

void DeviceInfoDispatcher::unregisterStorage(const QString& storageId)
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
            emit activeStorageChanged(m_activeStorage);
        }
    }
}

AbstractInfoStorage* DeviceInfoDispatcher::getStorage(const QString& storageId)
{
    return m_storages.value(storageId, nullptr);
}

void DeviceInfoDispatcher::setActiveStorage(const QString& storageId)
{
    if (!m_storages.contains(storageId) || m_activeStorageId == storageId) {
        Logger::logInfo(QString("Dispatcher tried setting a storage that is already set. Type: %1")
                                .arg(storageId)
                                .toStdString());
        return;
    }

    // Отключаем старое хранилище
    if (m_activeStorage)
        disconnect(m_activeStorage, nullptr, this, nullptr);

    m_activeStorageId = storageId;
    m_activeStorage = m_storages[storageId];

    // Пробрасываем сигналы нового хранилища
    connect(m_activeStorage, &AbstractInfoStorage::snChanged,
            this, &DeviceInfoDispatcher::snChanged);
    connect(m_activeStorage, &AbstractInfoStorage::timezoneChanged,
            this, &DeviceInfoDispatcher::timezoneChanged);
    connect(m_activeStorage, &AbstractInfoStorage::controlRangesChanged,
            this, &DeviceInfoDispatcher::controlRangesChanged);
    connect(m_activeStorage, &AbstractInfoStorage::dateTimeChanged,
            this, &DeviceInfoDispatcher::dateTimeChanged);
    connect(m_activeStorage, &AbstractInfoStorage::fwVersionChanged,
            this, &DeviceInfoDispatcher::fwVersionChanged);
<<<<<<< HEAD
    connect(m_activeStorage, &IInfoStorage::intervalChanged,
            this, &DeviceInfoDispatcher::intervalChanged);
    connect(m_activeStorage, &IInfoStorage::startDelayChanged,
=======
    connect(m_activeStorage, &AbstractInfoStorage::intervalChanged,
            this, &DeviceInfoDispatcher::intervalChanged);
    connect(m_activeStorage, &AbstractInfoStorage::startDelayChanged,
>>>>>>> dev1
            this, &DeviceInfoDispatcher::startDelayChanged);

    Logger::logInfo(QString("Storage dispatcher set a new storage: %1").arg(storageId).toStdString());
    emit activeStorageChanged(m_activeStorage);
}

QStringList DeviceInfoDispatcher::availableStorages() const
{
    return m_storages.keys();
}

AbstractInfoStorage* DeviceInfoDispatcher::activeStorage() const
{
    return m_activeStorage;
}

QString DeviceInfoDispatcher::activeStorageType() const
{
    return m_activeStorageId;
}

void DeviceInfoDispatcher::onActiveManagerChanged() {
    Logger::logInfo(">>> onActiveManagerChanged called, setting: " + m_factory->activeManagerType().toStdString());
    setActiveStorage(m_factory->activeManagerType());
    m_activeStorage->setModelDevice(m_factory->activeManagerType());
}
