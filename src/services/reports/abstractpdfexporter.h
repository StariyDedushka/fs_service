#ifndef ABSTRACTPDFEXPORTER_H
#define ABSTRACTPDFEXPORTER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QPdfWriter>
#include <QPainter>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include "iexportdataprovider.h"

class AbstractPdfExporter : public QObject
{
    Q_OBJECT
    QML_UNCREATABLE("Interface for pdf creators")

public:
    explicit AbstractPdfExporter(IExportDataProvider *dataProvider, QObject *parent = nullptr)
        : QObject(parent), m_dataProvider(dataProvider) {}
    virtual ~AbstractPdfExporter() = default;

public slots:
    virtual void createPdf() = 0;
    virtual QString createHeader() = 0;
    virtual void setInspectionsIncluded(bool included) { Q_UNUSED(included) }
    virtual void setTableIncluded(bool included) { Q_UNUSED(included) }
    virtual void setHeaderIncluded(bool included) { Q_UNUSED(included) }

signals:
    void generated();
    void generationError();

protected:
    IExportDataProvider *m_dataProvider = nullptr;

    // Общий метод открытия PDF
    void openPDF(const QString &filePath) const {
        QFileInfo fileInfo(filePath);
        if (!fileInfo.exists()) {
            qWarning("PDF file does not exist: %s", qPrintable(filePath));
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
    }
};

#endif // ABSTRACTPDFEXPORTER_H