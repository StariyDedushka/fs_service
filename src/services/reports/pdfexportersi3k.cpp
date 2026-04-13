#include "pdfexportersi3k.h"

PdfExporterSi3k::PdfExporterSi3k(UnifiedInfoStorage *storage)
    : m_storage(storage) {

}

void PdfExporterSi3k::createPdf(const QString &filePath)
{
    QPdfWriter writer(filePath);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(96); // DPI

    QPainter painter(&writer);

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


    painter.end();
}

QString PdfExporterSi3k::createBody() {
    QString text = "";
}

QString PdfExporterSi3k::createHeader() {
    QString text = "Изделие %1\tОрганизация\nМесторасположение изделия\t%2\n"
                   "%3\tОтветственное лицо\n%4\n"
                   "Серийный номер\t_______________\n"
                   "%5\n";

    return text;
}