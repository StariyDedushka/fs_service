#include "pdfexporter102.h"

PdfExporter102::PdfExporter102(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractPdfExporter(dataProvider, parent)
{
}

void PdfExporter102::createPdf()
{
    drawStandardReport(m_filePath);
}

QString PdfExporter102::createHeader()
{
    // Используем данные из IExportDataProvider
    QString text = QString(
                       "Изделие: %1\n"
                       "Организация: %2\n"
                       "Месторасположение изделия: %3\n"
                       "Ответственное лицо: %4\n"
                       "Серийный номер: %5\n"
                       "Подпись: ______________\n")
                       .arg(m_dataProvider ? m_dataProvider->getModelDevice() : QString())
                       .arg(m_dataProvider ? m_dataProvider->getCompany() : QString())
                       .arg(m_dataProvider ? m_dataProvider->getLocation() : QString())
                       .arg(m_dataProvider ? m_dataProvider->getResponsible() : QString())
                       .arg(m_dataProvider ? m_dataProvider->getSn() : QString());

    return text;
}