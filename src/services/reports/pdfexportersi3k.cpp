#include "pdfexportersi3k.h"

PdfExporterSi3k::PdfExporterSi3k(UnifiedInfoStorage *storage)
    : AbstractPdfExporter()
    , m_writer(m_filePath)
    , m_storage(storage) {

}

void PdfExporterSi3k::createPdf()
{
    constexpr int dpi = 300;
    m_writer.setPageSize(QPageSize(QPageSize::A4));
    m_writer.setPageMargins(QMarginsF(20, 15, 15, 15), QPageLayout::Millimeter);
    m_writer.setResolution(dpi);

    QPainter painter(&m_writer);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = painter.viewport().width();
    const int leftColX = 70;
    const int rightColX = 1100;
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
        int availableWidth = m_writer.width() - 40;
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
    drawRow("Диапазон нормы:",
            QString("%1..%2")
                .arg(QString::number(m_storage->getControlRangeLower(Sensors::TemperatureIn)) + " °C")
                .arg(QString::number(m_storage->getControlRangeUpper(Sensors::TemperatureIn)) + " °C"));
    drawRow("Периодичность измерения:", QString::number(m_storage->getMeasureInterval()) + " минут");
    drawRow("Задержка запуска регистрации:", QString::number(m_storage->getStartDelay()) + " минут");
    drawRow("Время начала регистрации:", m_storage->getLogStartTimeString());
    drawRow("Время конца регистрации:", m_storage->getLogEndTimeString());
    drawRow("Суммарная длительность регистрации:", m_storage->getLogDurationString());

    drawRow("", "");

    drawRow("Длительность в интервале НОРМА:", m_storage->getNormTimeString());
    drawRow("Длительность ПЕРЕОХЛАЖДЕНИЯ:", m_storage->getOvercoolingTimeString());
    drawRow("Длительность ПЕРЕГРЕВА:", m_storage->getOverheatingTimeString());
    drawRow("Длительность ВНЕ ИНТЕРВАЛА НОРМА:", m_storage->getViolationTimeString());

    drawRow("", "");

    drawRow("Максимальная температура:", QString::number(m_storage->getMaxTemperature()) + " °C");
    drawRow("Минимальная температура:", QString::number(m_storage->getMinTemperature()) + " °C");
    drawRow("Средняя температура:", QString::number(m_storage->getAverageTemperature()) + " °C");
    drawRow("Средневзвешенная температура:", QString::number(m_storage->getMedianTemperature()) + " °C");

    drawRow("", "");

    drawRow("РЕЗУЛЬТАТ РЕГИСТРАЦИИ:", "ВСТАВИТЬ ТЕКСТ");

    currentY += 20;



    painter.end();
    openPDF();
    emit generated();
}

// void PdfExporterSi3k::attachTablePage() {
    // QDir currentPath = m_filePath;
    // QFileInfoList info = currentPath.entryInfoList();
    // QFileInfo fileInfo = info.at(info.indexOf("si3k_table.xlsx"));
    // QFile file(fileInfo.absoluteFilePath());

    // if(!file.open(QFile::ReadOnly))
    //     return;

    // m_writer.addFileAttachment(fileInfo.absoluteFilePath(), file.readAll());
// }

QString PdfExporterSi3k::createHeader() {
    return QString("Устройство: %1\nОрганизация: %2\nМесторасположение изделия: %3\nОтветственное лицо: %4\nСерийный номер: %5\nПодпись: ______________")
        .arg(m_storage->getModelDevice())
        .arg(m_storage->getCompany())
        .arg(m_storage->getLocation())
        .arg(m_storage->getResponsible())
        .arg(m_storage->getSn());
}

void PdfExporterSi3k::openPDF() const {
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
