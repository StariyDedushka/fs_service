#ifndef PDFEXPORTERSI3K_H
#define PDFEXPORTERSI3K_H

#include "abstractpdfexporter.h"
#include <QPdfWriter>
#include <QPainter>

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

private:
    void drawStatPage(QPainter &painter);
    void drawInspectionsPage(QPainter &painter);
    void drawTablePage(QPainter &painter);
    void drawTableHeader(QPainter &painter, int &currentY, bool fullHeader);

    const int m_dpi = 300;
    QString m_filePath = "report_si3k.pdf";
    QPdfWriter m_writer{m_filePath};   // создаётся в конструкторе
    bool m_inspectionIncluded = false;
    bool m_dataTableIncluded = false;
    bool m_headerIncluded = false;      // отображение заголовка на каждой странице
};

#endif // PDFEXPORTERSI3K_H