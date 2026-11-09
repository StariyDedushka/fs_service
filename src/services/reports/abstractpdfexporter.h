#ifndef ABSTRACTPDFEXPORTER_H
#define ABSTRACTPDFEXPORTER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QPdfWriter>
#include <QPainter>
#include <QImage>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include "iexportdataprovider.h"

class AbstractPdfExporter : public QObject
{
    Q_OBJECT
    QML_UNCREATABLE("Interface for pdf creators")

public:
    explicit AbstractPdfExporter(IExportDataProvider *dataProvider, QObject *parent = nullptr)
        : QObject(parent), m_dataProvider(dataProvider) {}
    virtual ~AbstractPdfExporter() = default;

    // Called by ExportManager, once fresh chart captures are ready, before createPdf()
    // — replaces the old passive/racy chart.png disk side-channel. See
    // docs/claude/chart-export.md.
    void setChartImages(const QImage &temperature, const QImage &humidity) {
        m_temperatureChartImage = temperature;
        m_humidityChartImage = humidity;
    }

public slots:
    virtual void createPdf() = 0;
    virtual QString createHeader() = 0;
    virtual void setInspectionsIncluded(bool included) { Q_UNUSED(included) }
    virtual void setTableIncluded(bool included) { Q_UNUSED(included) }
    virtual void setHeaderIncluded(bool included) { Q_UNUSED(included) }
    // Called by ExportManager before createPdf(), once it has computed the
    // descriptive <модель>_<серийный номер>_<от>_<до>.pdf path. Each exporter's own
    // hardcoded default (e.g. "report_212.pdf") is only ever used as a fallback if
    // this is never called (e.g. a test driving the exporter directly).
    virtual void setOutputPath(const QString &path) = 0;

signals:
    void generated();
    void generationError();

protected:
    IExportDataProvider *m_dataProvider = nullptr;
    QImage m_temperatureChartImage;
    QImage m_humidityChartImage;

    // Shared 102/212 report body (see docs/claude/reports.md) — both exporters call
    // this unchanged today ("Report(102) == Report(212)"); either is free to stop
    // delegating and draw its own body the day they need to diverge, with no rewrite
    // required elsewhere.
    void drawStandardReport(const QString &filePath);

    // Second shared 102/212 report: a twice-daily (08:00/20:00) manual-reading
    // journal table, matching the reference report format the customer's field
    // tooling already produces (see docs/customer-corrections-analysis.md
    // Требование #17). Same sharing rationale as drawStandardReport() above — both
    // exporters call this unchanged; a model can stop delegating the day it needs
    // to diverge.
    void drawJournalReport(const QString &filePath);

    // Общий метод открытия PDF
    void openPDF(const QString &filePath) const {
        // Headless/test runs must not pop system viewers (unit tests set this).
        if (qEnvironmentVariableIsSet("FS_SERVICE_DISABLE_REPORT_OPEN"))
            return;
        QFileInfo fileInfo(filePath);
        if (!fileInfo.exists()) {
            qWarning("PDF file does not exist: %s", qPrintable(filePath));
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
    }

private:
    // Factored out of drawStandardReport() so drawJournalReport() can reuse the
    // identical header (Местоположение/Организация/Ответственное лицо row, then
    // Изделие/Датчик checkboxes/Серийный №/Следующая поверка + Подпись) instead of
    // duplicating ~140 lines of layout code — both reports use the exact same
    // header in the reference material this was built from. Advances `y` past
    // whatever it draws.
    void drawHeaderBlock(QPainter &painter, int pageWidth, int &y);
};

#endif // ABSTRACTPDFEXPORTER_H