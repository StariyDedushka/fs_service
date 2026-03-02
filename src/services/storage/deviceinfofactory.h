#ifndef DEVICEINFOFACTORY_H
#define DEVICEINFOFACTORY_H

#include <QObject>
#include "iinfostorage.h"
#include "../serial/serialmanagerfactory.h"

class DeviceInfoFactory : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList availableStorages READ availableStorages NOTIFY availableStoragesChanged)
    Q_PROPERTY(QString activeType READ activeStorageType NOTIFY activeStorageChanged)
    Q_PROPERTY(IInfoStorage* storage READ activeStorage NOTIFY activeStorageChanged)

public:
    explicit DeviceInfoFactory(SerialManagerFactory* factory = nullptr, QObject* parent = nullptr);
    void registerStorage(const QString& storageId, IInfoStorage* storage);
    void unregisterStorage(const QString& storageId);
    Q_INVOKABLE IInfoStorage* getStorage(const QString& storageId);
    Q_INVOKABLE void setActiveStorage(const QString& storageId);
    QStringList availableStorages() const;
    Q_INVOKABLE IInfoStorage* activeStorage() const;
    Q_INVOKABLE QString activeStorageType() const;

public slots:
    void onActiveManagerChanged();

signals:
    void storageRegistered(const QString& storageId);
    void storageUnregistered(const QString& storageId);
    void activeStorageChanged();
    void availableStoragesChanged();

private:

    QMap<QString, IInfoStorage*> m_storages;
    QString m_activeStorageId;
    IInfoStorage* m_activeStorage = nullptr;
    SerialManagerFactory* m_factory;
};

#endif
