#include "pdfexporter212.h"
#include <QFileInfo>

PdfExporter212::PdfExporter212(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractPdfExporter(dataProvider, parent)
{
}

void PdfExporter212::createPdf()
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

QString PdfExporter212::createHeader()
{
    return QString("Устройство: %1\nОрганизация: %2\nМесторасположение изделия: %3\nОтветственное лицо: %4\nСерийный номер: %5\nПодпись: ______________")
        .arg(m_dataProvider->getModelDevice())
        .arg(m_dataProvider->getCompany())
        .arg(m_dataProvider->getLocation())
        .arg(m_dataProvider->getResponsible())
        .arg(m_dataProvider->getSn());
}