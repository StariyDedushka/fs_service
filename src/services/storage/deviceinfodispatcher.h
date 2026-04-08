#ifndef DEVICEINFODISPATCHER_H
#define DEVICEINFODISPATCHER_H

#include <QObject>
#include "abstractinfostorage.h"
#include "../serial/serialmanagerdispatcher.h"

class DeviceInfoDispatcher : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList availableStorages READ availableStorages NOTIFY availableStoragesChanged)
    Q_PROPERTY(QString activeType READ activeStorageType NOTIFY activeStorageChanged)
    Q_PROPERTY(AbstractInfoStorage* storage READ activeStorage NOTIFY activeStorageChanged)

public:
    explicit DeviceInfoDispatcher(SerialManagerDispatcher* factory = nullptr, QObject* parent = nullptr);
    void registerStorage(const QString& storageId, AbstractInfoStorage* storage);
    void unregisterStorage(const QString& storageId);
    Q_INVOKABLE AbstractInfoStorage* getStorage(const QString& storageId);
    Q_INVOKABLE void setActiveStorage(const QString& storageId);
    QStringList availableStorages() const;
    Q_INVOKABLE AbstractInfoStorage* activeStorage() const;
    Q_INVOKABLE QString activeStorageType() const;

public slots:
    void onActiveManagerChanged();

signals:
    void storageRegistered(const QString& storageId);
    void storageUnregistered(const QString& storageId);
    void activeStorageChanged(AbstractInfoStorage* storage);
    void availableStoragesChanged();
    void fwVersionChanged();
    /**
     * @brief signals change in the timezoneShift parameter
     */
    void timezoneChanged();
    /**
     * @brief signals change in the current dateTime parameter
     */
    void dateTimeChanged();
    /**
     * @brief signals change in the current dateTime.time parameter
     */
    void timeChanged();
    /**
     * @brief signals change in the current dateTime.date parameter
     */
    void dateChanged();
    /**
     * @brief signals change in the current temperature control interval
     */
    void controlRangesChanged();

    /**
     * @brief signals change in the current serial number value
     */
    void snChanged();
    void intervalChanged();
    void startDelayChanged();

private:

    QMap<QString, AbstractInfoStorage*> m_storages;
    QString m_activeStorageId;
    AbstractInfoStorage* m_activeStorage = nullptr;
    SerialManagerDispatcher* m_factory;
};

#endif
