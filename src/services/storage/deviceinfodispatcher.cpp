// deviceinfodispatcher.cpp
#include "deviceinfodispatcher.h"

DeviceInfoDispatcher::DeviceInfoDispatcher(SerialManagerDispatcher* factory, QObject* parent)
    : QObject(parent)
    , m_factory(factory)
{
    if (m_factory) {
        // Используем новый сигнал activeProtocolChanged
        connect(m_factory, &SerialManagerDispatcher::activeProtocolChanged,
                this, &DeviceInfoDispatcher::onActiveProtocolChanged);
    }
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
    if (!m_storages.contains(storageId)) {
        Logger::logInfo(QString("Storage not found: %1").arg(storageId).toStdString());
        return;
    }

    if (m_activeStorageId == storageId) {
        return;
    }

    if (m_activeStorage) {
        disconnect(m_activeStorage, nullptr, this, nullptr);
    }

    m_activeStorageId = storageId;
    m_activeStorage = m_storages[storageId];

    // Проксируем сигналы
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
    connect(m_activeStorage, &AbstractInfoStorage::intervalChanged,
            this, &DeviceInfoDispatcher::intervalChanged);
    connect(m_activeStorage, &AbstractInfoStorage::startDelayChanged,
            this, &DeviceInfoDispatcher::startDelayChanged);

    Logger::logInfo(QString("Storage dispatcher set new storage: %1").arg(storageId).toStdString());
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

void DeviceInfoDispatcher::onActiveProtocolChanged()
{
    if (!m_factory) return;

    // Используем новый метод activeProtocol() вместо activeManagerType()
    QString activeProtocol = m_factory->activeProtocol();

    Logger::logInfo(">>> onActiveProtocolChanged called, setting: " + activeProtocol.toStdString());

    setActiveStorage(activeProtocol);

    if (m_activeStorage) {
        m_activeStorage->setModelDevice(activeProtocol);
    }
}