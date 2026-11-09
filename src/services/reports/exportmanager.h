// exportmanager.h
#ifndef EXPORTMANAGER_H
#define EXPORTMANAGER_H

#include <QObject>
#include <QMap>
#include <QVector>
#include <QVariantList>
#include <QImage>
#include <tuple>
#include "abstractexporttable.h"
#include "abstractpdfexporter.h"
#include "iexportdataprovider.h"

class ChartExportBridge;

class ExportManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList availableTables READ availableTables NOTIFY availableTablesChanged)
    Q_PROPERTY(QStringList availablePdfs READ availablePdfs NOTIFY availablePdfsChanged)
    Q_PROPERTY(QString activeTableType READ activeTableType NOTIFY activeTableChanged)
    Q_PROPERTY(QString activePdfType READ activePdfType NOTIFY activePdfChanged)

public:
    explicit ExportManager(IExportDataProvider *dataProvider, QObject *parent = nullptr);

    // Wires the hidden export-only chart rendering surface used to produce the
    // 102/212 report's two chart images. Optional: without it, generatePdf() just
    // skips chart capture (charts stay blank in the PDF) rather than failing.
    void setChartExportBridge(ChartExportBridge *bridge) { m_chartExportBridge = bridge; }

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


    // Folder generated reports are written to (chosen by the user, persisted in
    // Settings). Empty = not chosen yet -> the historical "<cwd>/reports" fallback.
    void setReportDirectory(const QString &directory) { m_reportDirectory = directory; }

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
    // Computes reports/<модель>_<серийный номер>_<от>_<до>.<extension>, creating the
    // reports/ subfolder (alongside wherever the app would otherwise have saved a
    // fixed-name file, i.e. QDir::currentPath()) if it doesn't exist yet. modelId is
    // "102"/"212"/"si3k" (m_activeTableId/m_activePdfId) -- mapped to a display name
    // (ТМФЦ-102 etc) for the filename. Falls back to a timestamp instead of the log
    // period if no log data is loaded yet (shouldn't normally happen -- generation is
    // only reachable once data exists -- but avoids an empty/malformed filename if it
    // ever does).
    QString buildDescriptiveOutputPath(const QString &modelId, const QString &extension) const;

    // Builds the (labels, temperature values, humidity values) series the export
    // chart pipeline needs, from IExportDataProvider::getLogData(), respecting
    // getIsExternalSensor(). Only used by the 102/212 chart-capture path below.
    std::tuple<QVariantList, QVariantList, QVariantList> buildChartSeries() const;
    // Requests one fixed-range single-series chart capture from m_chartExportBridge
    // and blocks (via a local QEventLoop, not a worker-thread invoke — the hidden
    // export view's WebEngine round-trip is inherently async on the main thread) until
    // ChartExportBridge::imageReady() fires for this variable or a safety timeout
    // elapses.
    QImage captureChartImage(const QString &variable, const QVariantList &labels,
                              const QVariantList &values, double rangeMin, double rangeMax,
                              double controlLower, double controlUpper);

    IExportDataProvider *m_dataProvider;
    ChartExportBridge *m_chartExportBridge = nullptr;

    QMap<QString, AbstractExportTable*> m_tables;
    QMap<QString, AbstractPdfExporter*> m_pdfs;

    QString m_activeTableId;
    QString m_activePdfId;
    AbstractExportTable *m_activeTable = nullptr;
    AbstractPdfExporter *m_activePdf = nullptr;
    QString m_reportDirectory;
};

#endif