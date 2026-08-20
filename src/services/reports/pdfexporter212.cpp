#include "pdfexporter212.h"

PdfExporter212::PdfExporter212(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractPdfExporter(dataProvider, parent)
{
}

void PdfExporter212::createPdf()
{
    drawStandardReport(m_filePath);
}

QString PdfExporter212::createHeader()
{
    return QString("Устройство: %1\nОрганизация: %2\nМесторасположение изделия: %3\nОтветственное лицо: %4\nСерийный номер: %5\nПодпись: ______________")
        .arg(m_dataProvider->getModelDevice())
        .arg(m_dataProvider->getCompany())
        .arg(m_dataProvider->getLocation())
        .arg(m_dataProvider->getResponsible())
        .arg(m_dataProvider->getSn());
}