
#ifndef PDFEXPORTER212_H
#define PDFEXPORTER212_H


#include "abstractpdfexporter.h"
/**
* @brief The PdfExporter class
*
* @details The PdfExporter class is responsible for analyzing temperature and humidityIn data by calculating the middle values for specific periods of the day.
* It aggregates this processed data and generates a detailed PDF journal, providing an insightful summary of daily environmental conditions.
* This class ensures precise data handling and offers an easy-to-read report format for comprehensive review.
*/
class PdfExporter212 : public AbstractPdfExporter
{
  Q_OBJECT

public:
    explicit PdfExporter212(UnifiedInfoStorage *storage);
    // void attachTablePage() override;
    // void attachInspectionsPage() override;

public slots:
    void createPdf() override;
    QString createHeader() override;
    void setInspectionsIncluded(bool included) override { return; }
    void setTableIncluded(bool included) override { return; }


signals:
    void pdfCreated();

private:
    void openPDF() const override;
    UnifiedInfoStorage *m_storage;
    QString m_filePath = "report_212.pdf";
};

#endif // PDFEXPORTER_H
