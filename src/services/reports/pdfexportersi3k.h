#ifndef PDFEXPORTERSI3K_H
#define PDFEXPORTERSI3K_H

#include "abstractpdfexporter.h"
#include <QPdfWriter>
#include <QPainter>
#include <memory>

class PdfExporterSi3k : public AbstractPdfExporter
{
    Q_OBJECT

public:
    explicit PdfExporterSi3k(IExportDataProvider *dataProvider, QObject *parent = nullptr);

public slots:
    void createPdf() override;
    QString createHeader() override;
    void setInspectionsIncluded(bool included) override;
    void setTableIncluded(bool included) override;
    void setHeaderIncluded(bool included) override;
    void setOutputPath(const QString &path) override { m_filePath = path; }

private:
    void drawStatPage(QPainter &painter);
    void drawInspectionsPage(QPainter &painter);
    void drawTablePage(QPainter &painter);
    void drawTableHeader(QPainter &painter, int &currentY, bool fullHeader);

    const int m_dpi = 300;
    QString m_filePath = "report_si3k.pdf";
    // Constructed fresh in createPdf() from the current m_filePath (matching
    // ExportTable*'s std::make_unique<QXlsx::Document> reset pattern) rather than
    // being a plain value member bound to whatever m_filePath held at object
    // construction — this instance is reused for the app's lifetime, and m_filePath
    // now changes per generation (see setOutputPath()), so a fixed-at-construction
    // QPdfWriter would silently keep writing to the very first path forever.
    std::unique_ptr<QPdfWriter> m_writer;
    bool m_inspectionIncluded = false;
    bool m_dataTableIncluded = false;
    bool m_headerIncluded = false;      // отображение заголовка на каждой странице
};

#endif // PDFEXPORTERSI3K_H