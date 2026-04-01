#ifndef EXPORTDISPATCHER_H
#define EXPORTDISPATCHER_H

#include <QObject>
#include <QMap>
#include <QString>
#include "abstractexporttable.h"
#include "logging.h"

/**
 * Фабрика для предоставления менеджеров через интерфейс AbstractExportTable.
 * Не зависит от конкретных реализаций или ApplicationContext.
 */
class ExportDispatcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableExporters READ availableExporters NOTIFY availableExportersChanged)
    Q_PROPERTY(QString activeType READ activeExporterType NOTIFY activeExporterChanged)
    Q_PROPERTY(AbstractExportTable* exporter READ activeExporter NOTIFY activeExporterChanged)

public:
    explicit ExportDispatcher(QObject* parent = nullptr);

    /**
     * Регистрация менеджера в фабрике.
     * Вызывается из ApplicationContext при создании менеджеров.
     */
    void registerExporter(const QString& exporterId, AbstractExportTable* exporter);

    /**
     * Удаление менеджера из фабрики.
     */
    void unregisterExporter(const QString& exporterId);

    /**
     * Получение менеджера по идентификатору.
     * QML-доступный метод.
     */
    Q_INVOKABLE AbstractExportTable* getExporter(const QString& exporterId);

    /**
     * Установка активного менеджера.
     * QML-доступный метод.
     */
    Q_INVOKABLE void setActiveExporter(const QString& exporterId);

    /**
     * Список доступных менеджеров для QML.
     */
    QStringList availableExporters() const;

    /**
     * Текущий активный менеджер.
     */
    Q_INVOKABLE AbstractExportTable* activeExporter() const;

    /**
     * Тип активного менеджера.
     */
    Q_INVOKABLE QString activeExporterType() const;


public slots:
    void setActiveStorage(AbstractInfoStorage *storage);


signals:
    void exporterRegistered(const QString& exporterId);
    void exporterUnregistered(const QString& exporterId);
    void activeExporterChanged();
    void availableExportersChanged();

private:

    QMap<QString, AbstractExportTable*> m_exporters;
    QString m_activeExporterId;
    AbstractExportTable* m_activeExporter = nullptr;
    AbstractInfoStorage* m_activeStorage = nullptr;
    QStringList m_pendingIds;
    bool m_searching = false;
};

#endif