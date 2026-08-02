#include "pdfexportersi3k.h"

PdfExporterSi3k::PdfExporterSi3k(UnifiedInfoStorage *storage)
    : AbstractPdfExporter()
    , m_writer(m_filePath)
    , m_storage(storage) {
}

void PdfExporterSi3k::drawStatPage(QPainter& painter) {
    painter.save();
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = m_writer.width();
    const int pageHeight = m_writer.height();
    const int leftColX = 70;
    const int rightColX = pageWidth - 900;
    int currentY = 60;

    // --- Заголовок ---
    QFont titleFont("Arial", 12, QFont::Bold);
    painter.setFont(titleFont);

    QString headerText = createHeader();
    QStringList headerLines = headerText.split("\n");
    for (const QString& line : std::as_const(headerLines)) {
        painter.drawText(QPoint(leftColX, currentY), line);
        currentY += painter.fontMetrics().height() + 15;
    }
    painter.drawText(QPoint(leftColX + 300, currentY), "Отчёт по циклу регистрации температуры");
    currentY += 50;
    painter.drawText(QPoint(leftColX + 300, currentY),
                     QString("С %1 по %2")
                         .arg(m_storage->getLogStartTimeString())
                         .arg(m_storage->getLogEndTimeString()));

    currentY += 90;

    // --- Изображение ---
    QImage image("chart.png");
    if (!image.isNull()) {
        qDebug() << "Original image size:" << image.size();

        int maxImageWidth = pageWidth - 60;
        int maxImageHeight = pageHeight / 2;

        QImage finalImage;
        if (image.width() > maxImageWidth || image.height() > maxImageHeight) {
            double scaleX = (double)maxImageWidth / image.width();
            double scaleY = (double)maxImageHeight / image.height();
            double scale = qMin(scaleX, scaleY);

            int newWidth = (int)(image.width() * scale);
            int newHeight = (int)(image.height() * scale);

            finalImage = image.scaled(newWidth, newHeight,
                                      Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation);
            qDebug() << "Scaled image to fit:" << finalImage.size();
        } else {
            finalImage = image;
            qDebug() << "Using original image size";
        }

        if (currentY + finalImage.height() > pageHeight - 50) {
            m_writer.newPage();
            currentY = 30;
        }

        int imageX = (pageWidth - finalImage.width()) / 2;
        painter.drawImage(QPoint(imageX, currentY), finalImage);
        qDebug() << "Image drawn at position:" << imageX << currentY << "size:" << finalImage.size();
        currentY += finalImage.height() + 40;
    } else {
        qDebug() << "Failed to load chart.png";
    }

    // --- Тело (две колонки) ---
    QFont nameFont("Arial", 12, QFont::Bold);
    QFont valueFont("Arial", 12);

    auto drawRow = [&](const QString& name, const QString& value) {
        if (currentY > pageHeight - 50) {
            m_writer.newPage();
            currentY = 30;
        }

        painter.setFont(nameFont);
        painter.drawText(QPoint(leftColX, currentY), name);

        painter.setFont(valueFont);
        painter.drawText(QPoint(rightColX, currentY), value);

        currentY += painter.fontMetrics().height() + 2;
    };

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

    QString violation = m_storage->getIsCriticalViolation() ? "НАРУШЕНИЕ" : "НОРМА";
    drawRow("РЕЗУЛЬТАТ РЕГИСТРАЦИИ:", violation);
    painter.restore();
}

void PdfExporterSi3k::drawInspectionsPage(QPainter& painter) {
    painter.save();
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = m_writer.width();
    const int pageHeight = m_writer.height();
    const int leftColX = 70;
    const int midColX = pageWidth / 2 - 100;
    const int rightColX = pageWidth - 700;
    int currentY = 60;

    // --- Заголовок ---
    QFont titleFont("Arial", 14, QFont::Bold);
    painter.setFont(titleFont);

    painter.drawText(QPoint(pageWidth / 2 - 300, currentY), "Данные об инспекциях");
    currentY += 50;

    // --- Тело (две колонки) ---
    QFont numFont("Arial", 12, QFont::Bold);
    QFont timeFont("Arial", 12);
    QFont durationFont("Arial", 12);


    int i = 0;
    auto inspections = m_storage->getInspectionDateTimes();
    for(auto& entry : inspections) {
        i++;
        painter.setFont(numFont);
        QString num = QString::number(i);
        QString numText = QString("Инспекция №") + num;
        painter.drawText(QPoint(leftColX, currentY), numText);

        painter.setFont(timeFont);
        QString timeStart = QDateTime::fromSecsSinceEpoch(entry.timeStart).toString("dd.MM.yyyy hh:mm:ss");
        QString timeEnd = QDateTime::fromSecsSinceEpoch(entry.timeStart).toString("dd.MM.yyyy hh:mm:ss");
        QString fromTo = timeStart +  " по " + timeEnd;
        painter.drawText(QPoint(midColX - 400, currentY), fromTo);
        painter.setFont(durationFont);
        long delta = (entry.timeEnd - entry.timeStart) * 60;
        QString duration = QString::number(delta) + " минут";
            painter.drawText(QPoint(rightColX, currentY), duration);
            currentY += painter.fontMetrics().height() + 2;
    }


    painter.restore();
}

void PdfExporterSi3k::createPdf()
{
    m_writer.setPageSize(QPageSize(QPageSize::A4));
    m_writer.setPageMargins(QMarginsF(10, 10, 10, 10), QPageLayout::Millimeter);
    m_writer.setResolution(m_dpi);
    m_writer.setTitle("Отчёт по циклу регистрации температуры");

    QPainter painter(&m_writer);

    qDebug() << "Drawing stat page...";
    drawStatPage(painter);
    qDebug() << "Stat page drawn";

    if(m_inspectionIncluded) {
        qDebug() << "Creating new page for inspections...";
        m_writer.newPage();
        drawInspectionsPage(painter);
    }

    if(m_dataTableIncluded) {
        qDebug() << "Creating new page for table...";
        m_writer.newPage();
        drawTablePage(painter);
    }

    painter.end();

    qDebug() << "PDF creation completed";
    openPDF();
    emit generated();
}

void PdfExporterSi3k::drawTablePage(QPainter& painter) {
    painter.save();
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const int pageWidth = m_writer.width();
    const int pageHeight = m_writer.height();

    const int marginLeft = 50;
    const int marginRight = 50;
    const int usableWidth = pageWidth - marginLeft - marginRight;

    const int col1Width = usableWidth * 0.35;
    const int col2Width = usableWidth * 0.20;
    const int col3Width = usableWidth * 0.22;
    const int col4Width = usableWidth * 0.23;
    const int tableWidth = col1Width + col2Width + col3Width + col4Width;
    const int startX = marginLeft + (usableWidth - tableWidth) / 2;

    QFont titleFont("Arial", 11, QFont::Bold);
    QFont headerFont("Arial", 9, QFont::Bold);
    QFont cellFont("Arial", 8);

    auto drawCell = [&](int x, int y, int w, int h, const QString& text,
                        const QColor& bgColor, bool bold = false,
                        Qt::Alignment align = Qt::AlignCenter) {
        painter.fillRect(x, y, w, h, bgColor);
        painter.setPen(QPen(Qt::black, 1));
        painter.drawRect(x, y, w, h);

        painter.setPen(Qt::black);
        QFont font = bold ? headerFont : cellFont;
        painter.setFont(font);

        QRect textRect(x + 3, y + 2, w - 6, h - 4);
        painter.drawText(textRect, align | Qt::TextWordWrap, text);
    };

    int currentY = 40;
    const int rowHeight = 40;
    const int titleRowHeight = 60;

    painter.setFont(titleFont);
    QRect titleRect(startX, currentY, tableWidth, titleRowHeight);
    painter.fillRect(titleRect, QColor(200, 200, 200));
    painter.setPen(QPen(Qt::black, 1));
    painter.drawRect(titleRect);
    painter.drawText(titleRect, Qt::AlignCenter,
                     "ТАБЛИЦА ТЕМПЕРАТУРЫ ТЕРМОРЕГИСТРАТОРА СИ-3К");
    currentY += titleRowHeight + 5;

    drawCell(startX, currentY, col1Width, rowHeight,
             "Серийный №", QColor(220, 220, 220), true);
    drawCell(startX + col1Width, currentY, tableWidth - col1Width, rowHeight,
             m_storage->getSn(), QColor(240, 240, 240));
    currentY += rowHeight;

    drawCell(startX, currentY, col1Width, rowHeight,
             "Промежуток", QColor(220, 220, 220), true);
    const QString period = "с " + m_storage->getLogStartTimeString() +
                           " по " + m_storage->getLogEndTimeString();
    drawCell(startX + col1Width, currentY, tableWidth - col1Width, rowHeight,
             period, QColor(240, 240, 240));
    currentY += rowHeight;

    drawCell(startX, currentY, col1Width, rowHeight,
             "Дата/время", QColor(180, 180, 180), true);
    drawCell(startX + col1Width, currentY, col2Width, rowHeight,
             "T,°С", QColor(180, 180, 180), true);
    drawCell(startX + col1Width + col2Width, currentY, col3Width, rowHeight,
             "Нарушение", QColor(180, 180, 180), true);
    drawCell(startX + col1Width + col2Width + col3Width, currentY, col4Width, rowHeight,
             "Контроль", QColor(180, 180, 180), true);
    currentY += rowHeight;

    drawCell(startX, currentY, col1Width, rowHeight,
             "Норма", QColor(220, 220, 220), true);
    const QString norm = "с " +
                         QString::number(m_storage->getControlRangeLower(Sensors::TemperatureIn), 'f', 1) +
                         " до " +
                         QString::number(m_storage->getControlRangeUpper(Sensors::TemperatureIn), 'f', 1);
    drawCell(startX + col1Width, currentY, tableWidth - col1Width, rowHeight,
             norm, QColor(240, 240, 240));
    currentY += rowHeight + 5;

    int dataRowCount = 0;
    const int bottomMargin = 50;

    for (const auto& entry : m_storage->getLogData()) {
        if (currentY + rowHeight > pageHeight - bottomMargin) {
            m_writer.newPage();
            currentY = 30;

            drawCell(startX, currentY, col1Width, rowHeight,
                     "Дата/время", QColor(180, 180, 180), true);
            drawCell(startX + col1Width, currentY, col2Width, rowHeight,
                     "T,°С", QColor(180, 180, 180), true);
            drawCell(startX + col1Width + col2Width, currentY, col3Width, rowHeight,
                     "Нарушение", QColor(180, 180, 180), true);
            drawCell(startX + col1Width + col2Width + col3Width, currentY, col4Width, rowHeight,
                     "Контроль", QColor(180, 180, 180), true);
            currentY += rowHeight;
        }

        QColor rowColor = (dataRowCount % 2 == 0) ?
                              QColor(255, 255, 255) : QColor(240, 240, 245);

        QString dateTime = QDateTime::fromSecsSinceEpoch(entry.timestamp)
                               .toString("dd.MM.yy hh:mm");
        drawCell(startX, currentY, col1Width, rowHeight, dateTime, rowColor);

        QString tempStr = QString::number(entry.tempCIn, 'f', 1);
        if (entry.isInspectionPoint) {
            tempStr = "|" + tempStr + "|";
        }
        QColor tempColor = rowColor;
        if (entry.tooCold) {
            tempColor = QColor(200, 220, 255);
        } else if (entry.tooHot) {
            tempColor = QColor(255, 200, 200);
        }
        drawCell(startX + col1Width, currentY, col2Width, rowHeight, tempStr, tempColor);

        QString violation = (entry.tooCold || entry.tooHot) ? "Да" : "Нет";
        QColor violationColor = (entry.tooCold || entry.tooHot) ?
                                    QColor(255, 220, 220) : rowColor;
        drawCell(startX + col1Width + col2Width, currentY, col3Width, rowHeight,
                 violation, violationColor);

        drawCell(startX + col1Width + col2Width + col3Width, currentY, col4Width, rowHeight,
                 "Да", rowColor);

        currentY += rowHeight;
        dataRowCount++;
    }

    painter.restore();

    QString xlsxPath = QDir::currentPath() + "/table_si3k.xlsx";
    QFile file(xlsxPath);
    if (file.open(QFile::ReadOnly)) {
        m_writer.addFileAttachment("table_si3k.xlsx", file.readAll());
        file.close();
        Logger::logInfo("XLSX file attached to PDF: " + xlsxPath);
    } else {
        Logger::logError("Could not open xlsx file for attachment: " + xlsxPath);
    }
}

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
        Logger::logError("Couldn't open the si3k PDF file's URL");
}