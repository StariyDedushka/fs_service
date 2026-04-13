#ifndef PDFEXPORTER_H
#define PDFEXPORTER_H

#include <QObject>
#include <QPdfWriter>
#include <QTextDocument>
#include <QTextCursor>
#include <QTextTableCell>
#include <QPrinter>
#include <QPainter>
#include <QDateTime>
#include <QDesktopServices>
#include <QUrl>
#include <QString>
#include "exportdatafrombytes.h"
#include "deviceinfodispatcher.h"
#include "globaldefines.h"
#include "unifiedinfostorage.h"

/**
* @brief The PdfExporter class
*
* @details The PdfExporter class is responsible for analyzing temperature and humidity data by calculating the middle values for specific periods of the day.
* It aggregates this processed data and generates a detailed PDF journal, providing an insightful summary of daily environmental conditions.
* This class ensures precise data handling and offers an easy-to-read report format for comprehensive review.
*/
class PdfExporter : public QObject
{
  Q_OBJECT

public:
  PdfExporter();


public slots:
 void createPdf(const QString &fileName);


signals:
 void pdfCreated();

private:
     QString location;
     QString organization;
     QString responsiblePerson;
     QString product;
     QString sensorType;
     QString serialNumber;
     QString nextCheckDate;
     UnifiedInfoStorage *storage;
     void drawHeader(QTextDocument &document) const;
     void drawEntries(QTextTable &table) const;
     void calculateRangeOfEachDay();
};

#endif // PDFEXPORTER_H
