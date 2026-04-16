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
    QImage image("chart.png");
    if (!image.isNull()) {
        // Масштабируем под ширину страницы с сохранением пропорций
        QImage scaled = image.scaledToWidth(pageWidth, Qt::SmoothTransformation);
        painter.drawImage(QPoint(0, 900), scaled);
    }
    // --- Тело ---
    QFont bodyFont("Arial", 12);
    painter.setFont(bodyFont);


    QRect bodyRect(0, 250, pageWidth, 600);
    painter.drawText(bodyRect, Qt::AlignLeft | Qt::TextWordWrap, createBody());


    painter.end();
}

QString PdfExporterSi3k::createBody() {
    return QString("Часовой пояс\t%1\n"
                   "Диапазон рабочих температур\t -30..60\n"
                   "Диапазон нормы\t%2..%3\n"
                   "Периодичность измерения\t%4\n"
                   "Задержка запуска регистрации\t%5\n"
                   "Время начала регистрации\t%6\n"
                   "Время конца регистрации\t%7\n"
                   "Суммарная длительность регистрации\t87\n"
                   "Длительность в интервале НОРМА\t%9\n"
                   "Длительность ПЕРЕОХЛАЖДЕНИЯ\t%10\n"
                   "Длительность ПЕРЕГРЕВА\t%11\n"
                   "Длительность ВНЕ ИНТЕРВАЛА НОРМА\t%12\n"
                   "Максимальная температура\t%13\n"
                   "Минимальная температура\t%14\n"
                   "Средняя температура\t%15\n"
                   "Средневзвешенная температура\t%16\n"
                   "РЕЗУЛЬТАТ РЕГИСТРАЦИИ\t%17\n")
        .arg(m_storage->getTimezone())
        .arg(m_storage->getControlRangeLower("temperature"))
        .arg(m_storage->getControlRangeUpper("temperature"))
        .arg(m_storage->getMeasureInterval())
        .arg(m_storage->getLogStartTimeString())
        .arg(m_storage->getLogEndTimeString())
        .arg(m_storage->getLogDurationString())
        .arg(m_storage->getNormTimeString())
        .arg(m_storage->getOvercoolingTimeString())
        .arg(m_storage->getOverheatingTimeString())
        .arg(m_storage->getViolationTimeString())
        .arg(m_storage->getMaxTemperature())
        .arg(m_storage->getMinTemperature())
        .arg(m_storage->getAverageTemperature())
        .arg(m_storage->getMedianTemperature())
        .arg("ВСТАВИТЬ ТЕКСТ");

}

QString PdfExporterSi3k::createHeader() {
    QString text = "Изделие %1\tОрганизация\nМесторасположение изделия\t%2\n"
                   "%3\tОтветственное лицо\n%4\n"
                   "Серийный номер\t_______________\n"
                   "%5\n";

    return text;
}