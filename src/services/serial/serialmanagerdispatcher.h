#ifndef SERIALMANAGERDISPATCHER_H
#define SERIALMANAGERDISPATCHER_H

#include <QObject>
#include <QMap>
#include <QString>
#include "iserialmanager.h"
#include "logging.h"

/**
 * Фабрика для предоставления менеджеров через интерфейс ISerialManager.
 * Не зависит от конкретных реализаций или ApplicationContext.
 */
class SerialManagerDispatcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableManagers READ availableManagers NOTIFY availableManagersChanged)
    Q_PROPERTY(QString activeType READ activeManagerType NOTIFY activeManagerChanged)
    Q_PROPERTY(ISerialManager* manager READ activeManager NOTIFY activeManagerChanged)

public:
    explicit SerialManagerDispatcher(QObject* parent = nullptr);

    Q_INVOKABLE void downloadData();
    Q_INVOKABLE void closeActivePort();
    /**
     * Регистрация менеджера в фабрике.
     * Вызывается из ApplicationContext при создании менеджеров.
     */
    void registerManager(const QString& managerId, ISerialManager* manager);

    /**
     * Удаление менеджера из фабрики.
     */
    void unregisterManager(const QString& managerId);

    /**
     * Получение менеджера по идентификатору.
     * QML-доступный метод.
     */
    Q_INVOKABLE ISerialManager* getManager(const QString& managerId);

    /**
     * Автоматическое определение актуального менеджера.
     * QML-доступный метод.
     */
    Q_INVOKABLE ISerialManager* detectActiveManager();

    /**
     * Установка активного менеджера.
     * QML-доступный метод.
     */
    Q_INVOKABLE void setActiveManager(const QString& managerId);

    /**
     * Список доступных менеджеров для QML.
     */
    QStringList availableManagers() const;

    /**
     * Текущий активный менеджер.
     */
    Q_INVOKABLE ISerialManager* activeManager() const;

    /**
     * Тип активного менеджера.
     */
    Q_INVOKABLE QString activeManagerType() const;

    Q_INVOKABLE void connectToDevice();


signals:
    void managerRegistered(const QString& managerId);
    void managerUnregistered(const QString& managerId);
    void activeManagerChanged();
    void availableManagersChanged();
    void deviceFound(const QString& id);
<<<<<<< HEAD
=======
    void failedToConnect();
>>>>>>> dev1

private:
    /**
     * Детектирование актуального менеджера на основе логики приложения.
     * Реализация зависит от требований бизнес-логики.
     */
    // QString detectManagerType() const;
    void startDetection();
    void tryNextManager();
    void searchNextInWorkerThread();

    QMap<QString, ISerialManager*> m_managers;
    QString m_activeManagerId;
    ISerialManager* m_activeManager = nullptr;
    QStringList m_pendingIds;
    bool m_searching = false;
};

#endif
