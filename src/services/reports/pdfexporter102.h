#ifndef PDFEXPORTER102_H
#define PDFEXPORTER102_H

#include "abstractpdfexporter.h"

class PdfExporter102 : public AbstractPdfExporter
{
    Q_OBJECT

public:
    explicit PdfExporter102(IExportDataProvider *dataProvider, QObject *parent = nullptr);

public slots:
    // Standard report body, shared with PdfExporter212 via
    // AbstractPdfExporter::drawStandardReport() — see that method's doc comment.
    void createPdf() override;
    QString createHeader() override;
    void setInspectionsIncluded(bool included) override { Q_UNUSED(included) }
    void setTableIncluded(bool included) override { Q_UNUSED(included) }
    void setOutputPath(const QString &path) override { m_filePath = path; }

private:
    QString m_filePath = "report_102.pdf";
};

#endif // PDFEXPORTER102_H