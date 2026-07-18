#ifndef ABSTRACTPDFEXPORTER_H
#define ABSTRACTPDFEXPORTER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QPdfWriter>
#include <QPainter>
#include <QDesktopServices>
#include <QUrl>

#include "unifiedinfostorage.h"
#include "logging.h"

/**
* @brief The PdfExporter class
*
* @details The PdfExporter class is responsible for analyzing temperature and humidityIn data by calculating the middle values for specific periods of the day.
* It aggregates this processed data and generates a detailed PDF journal, providing an insightful summary of daily environmental conditions.
* This class ensures precise data handling and offers an easy-to-read report format for comprehensive review.
*/
class AbstractPdfExporter : public QObject
{
    Q_OBJECT
    QML_UNCREATABLE("Interface for pdf creators")

// public:
//     virtual void attachTablePage() = 0;
//     virtual void attachInspectionsPage() = 0;
public slots:
    virtual void createPdf() = 0;
    virtual QString createHeader() = 0;
    virtual void setInspectionsIncluded(bool included) = 0;
    virtual void setTableIncluded(bool included) = 0;

signals:
    void generated();
    void generationError();

private:
    virtual void openPDF() const = 0;

};

#endif // PDFEXPORTER_H