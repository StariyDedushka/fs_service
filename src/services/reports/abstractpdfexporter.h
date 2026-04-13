#ifndef ABSTRACTPDFEXPORTER_H
#define ABSTRACTPDFEXPORTER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QPdfWriter>
#include <QPainter>
#include "globaldefines.h"
#include "unifiedinfostorage.h"

/**
* @brief The PdfExporter class
*
* @details The PdfExporter class is responsible for analyzing temperature and humidity data by calculating the middle values for specific periods of the day.
* It aggregates this processed data and generates a detailed PDF journal, providing an insightful summary of daily environmental conditions.
* This class ensures precise data handling and offers an easy-to-read report format for comprehensive review.
*/
class AbstractPdfExporter : public QObject
{
    Q_OBJECT
    QML_UNCREATABLE("Interface for pdf creators")


public slots:
    virtual void createPdf(const QString &fileName) = 0;
    virtual QString createHeader() = 0;
    virtual QString createBody() = 0;


signals:
    void pdfCreated();

};

#endif // PDFEXPORTER_H