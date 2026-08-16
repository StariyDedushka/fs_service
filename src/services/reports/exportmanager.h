// exportmanager.h
#ifndef EXPORTMANAGER_H
#define EXPORTMANAGER_H

#include <QObject>
#include <QMap>
#include <QVector>
#include "abstractexporttable.h"
#include "abstractpdfexporter.h"
#include "iexportdataprovider.h"

class ExportManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableTables READ availableTables NOTIFY availableTablesChanged)
    Q_PROPERTY(QStringList availablePdfs READ availablePdfs NOTIFY availablePdfsChanged)
    Q_PROPERTY(QString activeTableType READ activeTableType NOTIFY activeTableChanged)
    Q_PROPERTY(QString activePdfType READ activePdfType NOTIFY activePdfChanged)

public:
    explicit ExportManager(IExportDataProvider *dataProvider, QObject *parent = nullptr);

    // Регистрация экспортёров
    void registerTable(const QString &id, AbstractExportTable *table);
    void registerPdf(const QString &id, AbstractPdfExporter *pdf);
    void unregisterTable(const QString &id);
    void unregisterPdf(const QString &id);

    // Управление активными экспортёрами
    Q_INVOKABLE void setActiveTable(const QString &id);
    Q_INVOKABLE void setActivePdf(const QString &id);

    // Доступ к активным
    Q_INVOKABLE AbstractExportTable* activeTable() const;
    Q_INVOKABLE AbstractPdfExporter* activePdf() const;

    // Списки доступных
    QStringList availableTables() const;
    QStringList availablePdfs() const;
    QString activeTableType() const;
    QString activePdfType() const;


    // Настройки
    Q_INVOKABLE void setTableSettings(uint timeStep, bool headersOnEachPage);
    Q_INVOKABLE void setPdfSettings(bool includeInspections, bool includeTable, bool headersOnEachPage);
public slots:
    // Делегирование генерации
    Q_INVOKABLE void generateTable();
    Q_INVOKABLE void generatePdf();

signals:
    void availableTablesChanged();
    void availablePdfsChanged();
    void activeTableChanged();
    void activePdfChanged();
    void tableGenerated();
    void pdfGenerated();
    void generationError(const QString &message);

private:
    IExportDataProvider *m_dataProvider;

    QMap<QString, AbstractExportTable*> m_tables;
    QMap<QString, AbstractPdfExporter*> m_pdfs;

    QString m_activeTableId;
    QString m_activePdfId;
    AbstractExportTable *m_activeTable = nullptr;
    AbstractPdfExporter *m_activePdf = nullptr;
};

#endif