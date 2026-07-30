#ifndef PDFEXPORTERSI3K_H
#define PDFEXPORTERSI3K_H


#include "abstractpdfexporter.h"
/**
* @brief The PdfExporter class
*
* @details The PdfExporter class is responsible for analyzing temperature and humidityIn data by calculating the middle values for specific periods of the day.
* It aggregates this processed data and generates a detailed PDF journal, providing an insightful summary of daily environmental conditions.
* This class ensures precise data handling and offers an easy-to-read report format for comprehensive review.
*/
class PdfExporterSi3k : public AbstractPdfExporter
{
  Q_OBJECT

public:
    explicit PdfExporterSi3k(UnifiedInfoStorage *storage);

public slots:
    void createPdf() override;
    QString createHeader() override;
    void setInspectionsIncluded(bool included) override { m_inspectionIncluded = included; }
    void setTableIncluded(bool included) override { m_dataTableIncluded = included; }


signals:
    void pdfCreated();
private:
    const int m_dpi = 300;
    void drawStatPage(QPainter& painter);
    void attachPage();
    void drawTablePage(QPainter& painter);
    void drawInspectionsPage(QPainter& painter);
    void attachXlsxFile();
    QString m_filePath = "report_si3k.pdf";
    QPdfWriter m_writer;
    void openPDF() const override;
    UnifiedInfoStorage *m_storage;
    bool m_inspectionIncluded = false;
    bool m_dataTableIncluded = false;

};

#endif // PDFEXPORTER_H