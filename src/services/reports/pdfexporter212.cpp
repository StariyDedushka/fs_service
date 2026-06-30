
#include "pdfexporter212.h"

PdfExporter212::PdfExporter212(UnifiedInfoStorage *storage)
    : m_storage(storage) {

}

void PdfExporter212::createPdf()
{
    QPdfWriter m_writer(m_filePath);
    constexpr int dpi = 300;
    m_writer.setPageSize(QPageSize(QPageSize::A4));
    m_writer.setPageMargins(QMarginsF(20, 15, 15, 15), QPageLayout::Millimeter);
    m_writer.setResolution(dpi);

    QPainter painter(&m_writer);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = painter.viewport().width();
    const int leftColX = 70;
    const int rightColX = 1250;
    int currentY = 60;

    // --- Заголовок ---
    QFont titleFont("Arial", 12, QFont::Bold);
    painter.setFont(titleFont);

    QString headerText = createHeader();
    QStringList headerLines = headerText.split("\n");
    for (const QString& line : std::as_const(headerLines)) {
        painter.drawText(QPoint(leftColX, currentY), line);
        currentY += painter.fontMetrics().height() + 60;
    }
    painter.drawText(QPoint(leftColX + 100, currentY), "Отчёт по циклу регистрации температуры");
    currentY += 60;
    painter.drawText(QPoint(leftColX + 100, currentY),
                     QString("С %1 по %2")
                    .arg(m_storage->getLogStartTimeString())
                    .arg(m_storage->getLogEndTimeString()));

    currentY += 54;

    // --- Изображение ---
    QImage image("chart.png");
    if (!image.isNull()) {
        qDebug() << "Original image size:" << image.size();

        // Рассчитываем доступную ширину для изображения (с учетом полей)
        int availableWidth = m_writer.width() - 20;
        qDebug() << "Available width:" << availableWidth;

        // Если изображение шире доступного места, масштабируем, но с сохранением качества
        QImage finalImage;
        if (image.width() > availableWidth) {
            // Масштабируем с сохранением пропорций и высоким качеством
            finalImage = image.scaled(availableWidth,
                                      image.height() * availableWidth / image.width(),
                                      Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation);
            qDebug() << "Scaled image to fit:" << finalImage.size();
        } else {
            finalImage = image;
            qDebug() << "Using original image size";
        }

        // Проверяем, помещается ли изображение на странице
        if (currentY + finalImage.height() > painter.viewport().height() - 50) {
            m_writer.newPage();
            currentY = 30;
        }

        // Рисуем изображение
        painter.drawImage(QPoint(30, currentY), finalImage);
        qDebug() << "Image drawn at size:" << finalImage.size();
        currentY += finalImage.height() + 60;
    } else {
        qDebug() << "Failed to load chart.png";
    }

    // --- Тело (две колонки) ---
    QFont nameFont("Arial", 12, QFont::Bold);
    QFont valueFont("Arial", 12);

    auto drawRow = [&](const QString& name, const QString& value) {
        if (currentY > painter.viewport().height() - 50) {
            m_writer.newPage();
            currentY = 30;
        }

        painter.setFont(nameFont);
        painter.drawText(QPoint(leftColX, currentY), name);

        painter.setFont(valueFont);
        painter.drawText(QPoint(rightColX, currentY), value);

        currentY += painter.fontMetrics().height() + 2;
    };

    // Рисуем все строки
    drawRow("Часовой пояс: ", QString::number(m_storage->getTimezone()));
    drawRow("Диапазон рабочих температур:", "-30..60 °C");
    drawRow("Диапазон нормы температуры:",
            QString("%1..%2")
                .arg(QString::number(m_storage->getControlRangeLower(Sensors::TemperatureIn)) + " °C")
                .arg(QString::number(m_storage->getControlRangeUpper(Sensors::TemperatureIn)) + " °C"));
    drawRow("Диапазон нормы влажности:",
            QString("%1..%2")
                .arg(QString::number(m_storage->getControlRangeLower(Sensors::HumidityIn)) + "%")
                .arg(QString::number(m_storage->getControlRangeUpper(Sensors::HumidityIn)) + "%"));
    drawRow("Время начала регистрации:", m_storage->getLogStartTimeString());
    drawRow("Время конца регистрации:", m_storage->getLogEndTimeString());
    drawRow("Суммарная длительность регистрации:", m_storage->getLogDurationString());

    drawRow("", "");

    drawRow("Длительность в интервале НОРМА:", m_storage->getNormTimeString());
    drawRow("Длительность ПЕРЕОХЛАЖДЕНИЯ:", m_storage->getOvercoolingTimeString());
    drawRow("Длительность ПЕРЕГРЕВА:", m_storage->getOverheatingTimeString());
    drawRow("Длительность НЕДОСТАТОЧНОЙ ВЛАЖНОСТИ:", m_storage->getOverheatingTimeString());
    drawRow("Длительность ИЗБЫТОЧНОЙ ВЛАЖНОСТИ:", m_storage->getOvercoolingTimeString());
    drawRow("Длительность ВНЕ ИНТЕРВАЛА НОРМА:", m_storage->getViolationTimeString());

    drawRow("", "");

    drawRow("Максимальная температура:", QString::number(m_storage->getMaxTemperature()) + " °C");
    drawRow("Минимальная температура:", QString::number(m_storage->getMinTemperature()) + " °C");
    drawRow("Средняя температура:", QString::number(m_storage->getAverageTemperature()) + " °C");
    drawRow("Средневзвешенная температура:", QString::number(m_storage->getMedianTemperature()) + " °C");

    drawRow("Максимальная влажность:", QString::number(m_storage->getMaxHumidity()) + "%");
    drawRow("Минимальная влажность:", QString::number(m_storage->getMinHumidity()) + "%");
    drawRow("Средняя влажность:", QString::number(m_storage->getAverageHumidity()) + "%");
    drawRow("Средневзвешенная влажность:", QString::number(m_storage->getAverageWeightedHumidity()) + "%");

    drawRow("", "");

    drawRow("РЕЗУЛЬТАТ РЕГИСТРАЦИИ:", "ВСТАВИТЬ ТЕКСТ");

    currentY += 20;


    openPDF();
    painter.end();
    emit generated();
}

QString PdfExporter212::createHeader() {
    return QString("Устройство: %1\nОрганизация: %2\nМесторасположение изделия: %3\nОтветственное лицо: %4\nСерийный номер: %5\nПодпись: ______________")
        .arg(m_storage->getModelDevice())
        .arg(m_storage->getCompany())
        .arg(m_storage->getLocation())
        .arg(m_storage->getResponsible())
        .arg(m_storage->getSn());
}

void PdfExporter212::openPDF() const {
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
