#ifndef PDFEXPORTERSI3K_H
#define PDFEXPORTERSI3K_H


#include "abstractpdfexporter.h"
/**
* @brief The PdfExporter class
*
* @details The PdfExporter class is responsible for analyzing temperature and humidity data by calculating the middle values for specific periods of the day.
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
    QString createBody() override;


signals:
    void pdfCreated();
private:
    UnifiedInfoStorage *m_storage;
    QString m_filePath = "report.pdf";

};

#endif // PDFEXPORTER_H