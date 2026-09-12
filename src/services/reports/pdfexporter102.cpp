#include "pdfexporter102.h"
#include <QFileInfo>

PdfExporter102::PdfExporter102(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractPdfExporter(dataProvider, parent)
{
}

void PdfExporter102::createPdf()
{
    drawStandardReport(m_filePath);

    // Second, separate file alongside the standard report -- matches the reference
    // report set this was built from (Требование #17), which always produces the
    // twice-daily journal as its own PDF, not an extra page appended to the chart
    // report. "_journal" inserted before the extension, same base name/folder
    // ExportManager::buildDescriptiveOutputPath() already picked for m_filePath.
    const QFileInfo info(m_filePath);
    const QString journalPath = info.path() + "/" + info.completeBaseName() + "_journal." + info.suffix();
    drawJournalReport(journalPath);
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