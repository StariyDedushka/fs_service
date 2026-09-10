#ifndef PDFEXPORTER212_H
#define PDFEXPORTER212_H

#include "abstractpdfexporter.h"

class PdfExporter212 : public AbstractPdfExporter
{
    Q_OBJECT

public:
    explicit PdfExporter212(IExportDataProvider *dataProvider, QObject *parent = nullptr);

public slots:
    // Standard report body, shared with PdfExporter102 via
    // AbstractPdfExporter::drawStandardReport() — see that method's doc comment.
    void createPdf() override;
    QString createHeader() override;
    void setInspectionsIncluded(bool included) override { Q_UNUSED(included) }
    void setTableIncluded(bool included) override { Q_UNUSED(included) }
    void setOutputPath(const QString &path) override { m_filePath = path; }

private:
    QString m_filePath = "report_212.pdf";
};

#endif // PDFEXPORTER212_H