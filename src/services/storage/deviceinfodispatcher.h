// deviceinfodispatcher.h
#ifndef DEVICEINFODISPATCHER_H
#define DEVICEINFODISPATCHER_H

#include <QObject>
#include "unifiedinfostorage.h"

class DeviceInfoDispatcher : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList availableStorages READ availableStorages NOTIFY availableStoragesChanged)
    Q_PROPERTY(QString activeType READ activeStorageType NOTIFY activeStorageChanged)
    Q_PROPERTY(UnifiedInfoStorage* storage READ activeStorage NOTIFY activeStorageChanged)

public:
    explicit DeviceInfoDispatcher(QObject* parent = nullptr);

    void registerStorage(const QString& storageId, UnifiedInfoStorage* storage);
    void unregisterStorage(const QString& storageId);

    Q_INVOKABLE UnifiedInfoStorage* getStorage(const QString& storageId);
    Q_INVOKABLE void setActiveStorage(const QString& storageId);

    QStringList availableStorages() const;
    Q_INVOKABLE UnifiedInfoStorage* activeStorage() const;
    Q_INVOKABLE QString activeStorageType() const;

public slots:
    void onActiveProtocolChanged();

signals:
    void storageRegistered(const QString& storageId);
    void storageUnregistered(const QString& storageId);
    void activeStorageChanged(UnifiedInfoStorage* storage);
    void availableStoragesChanged();
    void fwVersionChanged();
    void timezoneChanged();
    void dateTimeChanged();
    void timeChanged();
    void dateChanged();
    void controlRangesChanged();
    void snChanged();
    void intervalChanged();
    void startDelayChanged();

private:
    QMap<QString, UnifiedInfoStorage*> m_storages;
    QString m_activeStorageId;
    UnifiedInfoStorage* m_activeStorage = nullptr;
};

#endif // DEVICEINFODISPATCHER_H