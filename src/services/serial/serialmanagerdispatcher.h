#ifndef SERIALMANAGERDISPATCHER_H
#define SERIALMANAGERDISPATCHER_H

#include <QObject>
#include <QMap>
#include <QString>
#include "abstractserialmanager.h"
#include "logging.h"

/**
 * Фабрика для предоставления менеджеров через интерфейс AbstractSerialManager.
 * Не зависит от конкретных реализаций или ApplicationContext.
 */
class SerialManagerDispatcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableManagers READ availableManagers NOTIFY availableManagersChanged)
    Q_PROPERTY(QString activeType READ activeManagerType NOTIFY activeManagerChanged)
    Q_PROPERTY(AbstractSerialManager* manager READ activeManager NOTIFY activeManagerChanged)

public:
    explicit SerialManagerDispatcher(QObject* parent = nullptr);

    Q_INVOKABLE void downloadData();
    Q_INVOKABLE void closeActivePort();
    /**
     * Регистрация менеджера в фабрике.
     * Вызывается из ApplicationContext при создании менеджеров.
     */
    void registerManager(const QString& managerId, AbstractSerialManager* manager);

    /**
     * Удаление менеджера из фабрики.
     */
    void unregisterManager(const QString& managerId);

    /**
     * Получение менеджера по идентификатору.
     * QML-доступный метод.
     */
    Q_INVOKABLE AbstractSerialManager* getManager(const QString& managerId);

    /**
     * Автоматическое определение актуального менеджера.
     * QML-доступный метод.
     */
    Q_INVOKABLE AbstractSerialManager* detectActiveManager();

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
    Q_INVOKABLE AbstractSerialManager* activeManager() const;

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
<<<<<<< HEAD
=======
    void failedToConnect();
>>>>>>> dev1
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

    QMap<QString, AbstractSerialManager*> m_managers;
    QString m_activeManagerId;
    AbstractSerialManager* m_activeManager = nullptr;
    QStringList m_pendingIds;
    bool m_searching = false;
};

#endif
