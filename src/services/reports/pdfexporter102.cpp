
#include "pdfexporter102.h"

PdfExporter102::PdfExporter102(UnifiedInfoStorage *storage)
    : m_storage(storage) {

}

void PdfExporter102::createPdf()
{
    QPdfWriter m_writer(m_filePath);
    m_writer.setPageSize(QPageSize(QPageSize::A4));
    m_writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    m_writer.setResolution(96); // DPI

    QPainter painter(&m_writer);

    const int pageWidth = painter.viewport().width();

    // --- Заголовок ---
    QFont titleFont("Arial", 24, QFont::Bold);
    painter.setFont(titleFont);
    painter.drawText(QRect(0, 0, pageWidth, 200), Qt::AlignHCenter, createHeader());

    // --- Изображение ---
    QImage image(":/path/to/image.png"); // или абсолютный путь
    if (!image.isNull()) {
        // Масштабируем под ширину страницы с сохранением пропорций
        QImage scaled = image.scaledToWidth(pageWidth, Qt::SmoothTransformation);
        painter.drawImage(QPoint(0, 900), scaled);
    }
    // --- Тело ---
    QFont bodyFont("Arial", 12);
    painter.setFont(bodyFont);

    QString bodyText =
        "Это основной текст документа. Здесь может быть любое содержимое: "
        "описание, данные, результаты. Qt автоматически выводит текст в "
        "указанном прямоугольнике.";

    QRect bodyRect(0, 250, pageWidth, 600);
    painter.drawText(bodyRect, Qt::AlignLeft | Qt::TextWordWrap, bodyText);


    openPDF();
    painter.end();
    emit generated();
}

QString PdfExporter102::createHeader() {
    QString text = "Изделие %1\tОрганизация\nМесторасположение изделия\t%2\n"
                   "%3\tОтветственное лицо\n%4\n"
                   "Серийный номер\t_______________\n"
                   "%5\n";

    return text;
}

void PdfExporter102::openPDF() const {
    QUrl fileUrl = QUrl::fromLocalFile(m_filePath);
    QFileInfo fileInfo(m_filePath);
    if(!fileInfo.exists()) {
        Logger::logError("Couldn't find PDF file to open");
        return;
    }
    bool success = QDesktopServices::openUrl(fileUrl);
    if(!success)
        Logger::logError("Couldn't open the 212 PDF file's URL");
}