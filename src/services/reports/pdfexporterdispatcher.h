#ifndef PDFEXPORTDISPATCHER_H
#define PDFEXPORTDISPATCHER_H

#include <QObject>
#include <QMap>
#include <QString>
#include "abstractpdfexporter.h"
#include "logging.h"

/**
 * Фабрика для предоставления менеджеров через интерфейс AbstractPdfExporter.
 * Не зависит от конкретных реализаций или ApplicationContext.
 */
class PdfExporterDispatcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableExporters READ availableExporters NOTIFY availableExportersChanged)
    Q_PROPERTY(QString activeType READ activeExporterType NOTIFY activeExporterChanged)
    Q_PROPERTY(AbstractPdfExporter* exporter READ activeExporter NOTIFY activeExporterChanged)

public:
    explicit PdfExporterDispatcher(QObject* parent = nullptr);

    /**
     * Регистрация менеджера в фабрике.
     * Вызывается из ApplicationContext при создании менеджеров.
     */
    void registerExporter(const QString& exporterId, AbstractPdfExporter* exporter);

    /**
     * Удаление менеджера из фабрики.
     */
    void unregisterExporter(const QString& exporterId);

    /**
     * Получение менеджера по идентификатору.
     * QML-доступный метод.
     */
    Q_INVOKABLE AbstractPdfExporter* getExporter(const QString& exporterId);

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
    Q_INVOKABLE AbstractPdfExporter* activeExporter() const;

    /**
     * Тип активного менеджера.
     */
    Q_INVOKABLE QString activeExporterType() const;

    // void onActiveStorageChanged(UnifiedInfoStorage *storage);

public slots:
    void onGenerationRequested(const QString& exporter);

signals:
    void exporterRegistered(const QString& exporterId);
    void exporterUnregistered(const QString& exporterId);
    void activeExporterChanged();
    void availableExportersChanged();

private:

    QMap<QString, AbstractPdfExporter*> m_exporters;
    QString m_activeExporterId;
    AbstractPdfExporter* m_activeExporter = nullptr;
};

#endif