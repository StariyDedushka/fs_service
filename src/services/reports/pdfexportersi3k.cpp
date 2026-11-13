#include "pdfexportersi3k.h"
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <QDateTime>

namespace {
// Standard Russian numeral-agreement rule for "минута" (n % 100 in 11..14 always
// takes the genitive-plural form, regardless of the last digit -- that's what the
// n % 10 check alone would get wrong for 11-14).
QString minutesRu(int n)
{
    int mod100 = std::abs(n) % 100;
    int mod10 = mod100 % 10;
    if (mod100 >= 11 && mod100 <= 14)
        return QString::number(n) + " минут";
    if (mod10 == 1)
        return QString::number(n) + " минуту";
    if (mod10 >= 2 && mod10 <= 4)
        return QString::number(n) + " минуты";
    return QString::number(n) + " минут";
}
}

PdfExporterSi3k::PdfExporterSi3k(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractPdfExporter(dataProvider, parent)
{
}

void PdfExporterSi3k::createPdf()
{
    if (!m_dataProvider) {
        qWarning("PdfExporterSi3k: data provider is null");
        emit generationError();
        return;
    }

    // Fresh QPdfWriter every call, bound to the current m_filePath (set via
    // setOutputPath() before this runs) -- this instance is reused for the app's
    // lifetime, so a value member constructed once from the original default path
    // would never pick up a later path change. Same "fresh state per call" pattern
    // ExportTable102/212/Si3k already use for their QXlsx::Document.
    m_writer = std::make_unique<QPdfWriter>(m_filePath);
    m_writer->setPageSize(QPageSize(QPageSize::A4));
    m_writer->setPageMargins(QMarginsF(10, 10, 10, 10), QPageLayout::Millimeter);
    m_writer->setResolution(m_dpi);
    m_writer->setTitle("Отчёт по циклу регистрации температуры");

    QPainter painter(m_writer.get());

    qDebug() << "Drawing stat page...";
    drawStatPage(painter);

    if (m_inspectionIncluded) {
        qDebug() << "Creating new page for inspections...";
        m_writer->newPage();
        drawInspectionsPage(painter);
    }

    if (m_dataTableIncluded) {
        qDebug() << "Creating new page for table...";
        m_writer->newPage();
        drawTablePage(painter);
    }

    painter.end();

    qDebug() << "PDF creation completed";
    openPDF(m_filePath);
    emit generated();
}

QString PdfExporterSi3k::createHeader()
{
    // getModelDevice() returns the raw internal model code ("si3k"), not a
    // display name -- hardcoded here rather than via a shared mapping, since
    // this file only ever represents this one model (matches how 102/212's own
    // headers hardcode their own "ТМФЦ" prefix instead of formatting the code).
    return QString("Устройство: %1\nОрганизация: %2\nМесторасположение изделия: %3\nОтветственное лицо: %4\nСерийный номер: %5\nПодпись: ______________")
        .arg(QStringLiteral("СИ-3К"))
        .arg(m_dataProvider->getCompany())
        .arg(m_dataProvider->getLocation())
        .arg(m_dataProvider->getResponsible())
        .arg(m_dataProvider->getSn());
}

void PdfExporterSi3k::setInspectionsIncluded(bool included)
{
    m_inspectionIncluded = included;
}

void PdfExporterSi3k::setTableIncluded(bool included)
{
    m_dataTableIncluded = included;
}

void PdfExporterSi3k::setHeaderIncluded(bool included)
{
    m_headerIncluded = included;
}


void PdfExporterSi3k::drawStatPage(QPainter &painter)
{
    painter.save();
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = m_writer->width();
    const int pageHeight = m_writer->height();
    const int leftColX = 70;
    const int rightColX = pageWidth - 900;
    int currentY = 60;

    QFont titleFont("Arial", 12, QFont::Bold);
    painter.setFont(titleFont);

    QString headerText = createHeader();
    const QStringList headerLines = headerText.split("\n");
    for (const QString &line : headerLines) {
        painter.drawText(QPoint(leftColX, currentY), line);
        currentY += painter.fontMetrics().height() + 15;
    }
    painter.drawText(QPoint(leftColX + 300, currentY), "Отчёт по циклу регистрации температуры");
    currentY += 50;
    painter.drawText(QPoint(leftColX + 300, currentY),
                     QString("С %1 по %2")
                         .arg(m_dataProvider->getLogStartTimeString())
                         .arg(m_dataProvider->getLogEndTimeString()));
    currentY += 90;

    // Delivered synchronously by ExportManager::generatePdf() before createPdf() runs
    // (via setChartImages(), same mechanism 102/212 already use) -- replaces the old
    // chart.png disk file, which was written asynchronously by the live interactive
    // chart on a 500ms debounce with no guarantee it was ever refreshed for the
    // current log period. si3k has no humidity data, so m_humidityChartImage is
    // never populated/used here.
    const QImage &image = m_temperatureChartImage;
    if (!image.isNull()) {
        int maxImageWidth = pageWidth - 60;
        int maxImageHeight = pageHeight / 2;

        QImage finalImage;
        if (image.width() > maxImageWidth || image.height() > maxImageHeight) {
            double scaleX = (double)maxImageWidth / image.width();
            double scaleY = (double)maxImageHeight / image.height();
            double scale = qMin(scaleX, scaleY);
            int newWidth = (int)(image.width() * scale);
            int newHeight = (int)(image.height() * scale);
            finalImage = image.scaled(newWidth, newHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        } else {
            finalImage = image;
        }

        if (currentY + finalImage.height() > pageHeight - 50) {
            m_writer->newPage();
            currentY = 30;
        }

        int imageX = (pageWidth - finalImage.width()) / 2;
        painter.drawImage(QPoint(imageX, currentY), finalImage);
        currentY += finalImage.height() + 40;
    } else {
        qDebug() << "PdfExporterSi3k: no temperature chart image was delivered before createPdf()";
    }

    QFont nameFont("Arial", 12, QFont::Bold);
    QFont valueFont("Arial", 12);

    auto drawRow = [&](const QString &name, const QString &value) {
        if (currentY > pageHeight - 50) {
            m_writer->newPage();
            currentY = 30;
        }
        painter.setFont(nameFont);
        painter.drawText(QPoint(leftColX, currentY), name);
        painter.setFont(valueFont);
        painter.drawText(QPoint(rightColX, currentY), value);
        currentY += painter.fontMetrics().height() + 2;
    };

    drawRow("Часовой пояс: ", QString::number(m_dataProvider->getTimezone()));
    drawRow("Диапазон рабочих температур:", "-30..60 °C");
    drawRow("Диапазон нормы:",
            QString("%1..%2 °C")
                .arg(QString::number(m_dataProvider->getControlRangeLower(Sensors::TemperatureIn)))
                .arg(QString::number(m_dataProvider->getControlRangeUpper(Sensors::TemperatureIn))));
    drawRow("Периодичность измерения:", minutesRu(m_dataProvider->getMeasureInterval()));
    drawRow("Задержка запуска регистрации:", minutesRu(m_dataProvider->getStartDelay()));
    drawRow("Время начала регистрации:", m_dataProvider->getLogStartTimeString());
    drawRow("Время конца регистрации:", m_dataProvider->getLogEndTimeString());
    drawRow("Суммарная длительность регистрации:", m_dataProvider->getLogDurationString());
    drawRow("", "");
    drawRow("Длительность в интервале НОРМА:", m_dataProvider->getNormTimeString());
    drawRow("Длительность ПЕРЕОХЛАЖДЕНИЯ:", m_dataProvider->getOvercoolingTimeString());
    drawRow("Длительность ПЕРЕГРЕВА:", m_dataProvider->getOverheatingTimeString());
    drawRow("Длительность ВНЕ ИНТЕРВАЛА НОРМА:", m_dataProvider->getViolationTimeString());
    drawRow("", "");
    drawRow("Максимальная температура:", QString::number(m_dataProvider->getMaxTemperature()) + " °C");
    drawRow("Минимальная температура:", QString::number(m_dataProvider->getMinTemperature()) + " °C");
    drawRow("Средняя температура:", QString::number(m_dataProvider->getAverageTemperature()) + " °C");
    drawRow("Средневзвешенная температура:", QString::number(m_dataProvider->getMedianTemperature()) + " °C");
    drawRow("", "");
    // The verdict is defined by the DEVICE's dynamic tolerance table: each range has
    // an allowedDuration and a type (one-off / cumulative), and the counters read
    // from the device are compared against it. Any raw excursion is NOT a violation
    // by itself. If the table/counters have not been read, say so instead of
    // guessing (previously this printed НОРМА with empty counters, then an equally
    // wrong "any violation = НАРУШЕНИЕ" fallback was tried and rejected by the
    // customer: the table is stored in the device and is dynamic).
    QString violation;
    if (!m_dataProvider->getViolationDataReady())
        violation = "НЕТ ДАННЫХ";
    else
        violation = m_dataProvider->getIsCriticalViolation() ? "НАРУШЕНИЕ" : "НОРМА";
    drawRow("РЕЗУЛЬТАТ РЕГИСТРАЦИИ:", violation);

    painter.restore();
}

void PdfExporterSi3k::drawInspectionsPage(QPainter &painter)
{
    painter.save();
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = m_writer->width();
    const int leftColX = 70;
    const int midColX = pageWidth / 2 - 100;
    const int rightColX = pageWidth - 400;
    int currentY = 60;

    QFont titleFont("Arial", 14, QFont::Bold);
    painter.setFont(titleFont);
    painter.drawText(QPoint(pageWidth / 2 - 300, currentY), "Данные об инспекциях");
    currentY += 100;

    QFont numFont("Arial", 12, QFont::Bold);
    QFont timeFont("Arial", 12);
    QFont durationFont("Arial", 12);

    int i = 0;
    const auto inspections = m_dataProvider->getInspectionDateTimes();
    for (const auto &entry : inspections) {
        i++;
        painter.setFont(numFont);
        painter.drawText(QPoint(leftColX, currentY), QString("Инспекция №%1").arg(i));

        painter.setFont(timeFont);
        QString timeStart = QDateTime::fromSecsSinceEpoch(entry.timeStart).toString("dd.MM.yyyy hh:mm:ss");
        QString timeEnd = QDateTime::fromSecsSinceEpoch(entry.timeEnd).toString("dd.MM.yyyy hh:mm:ss");
        painter.drawText(QPoint(midColX - 400, currentY), timeStart + " по " + timeEnd);

        painter.setFont(durationFont);
        qint64 deltaSeconds = entry.timeEnd - entry.timeStart;
        qint64 deltaMinutes = deltaSeconds / 60;  // Исправлено: деление вместо умножения
        painter.drawText(QPoint(rightColX, currentY), minutesRu(static_cast<int>(deltaMinutes)));

        currentY += painter.fontMetrics().height() + 2;
    }

    painter.restore();
}


void PdfExporterSi3k::drawTableHeader(QPainter &painter, int &currentY, bool fullHeader)
{
    const int pageWidth = m_writer->width();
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

    auto drawCell = [&](int x, int y, int w, int h, const QString &text,
                        const QColor &bgColor, bool bold = false,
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

    const int rowHeight = 40;
    const int titleRowHeight = 60;

    if (fullHeader) {
        // Полный заголовок для первой страницы или когда m_headerIncluded == true

        // Заголовок таблицы
        painter.setFont(titleFont);
        QRect titleRect(startX, currentY, tableWidth, titleRowHeight);
        painter.fillRect(titleRect, QColor(200, 200, 200));
        painter.setPen(QPen(Qt::black, 1));
        painter.drawRect(titleRect);
        painter.drawText(titleRect, Qt::AlignCenter, "ТАБЛИЦА ТЕМПЕРАТУРЫ ТЕРМОРЕГИСТРАТОРА СИ-3К");
        currentY += titleRowHeight + 5;

        // Серийный номер
        drawCell(startX, currentY, col1Width, rowHeight, "Серийный №", QColor(220, 220, 220), true);
        drawCell(startX + col1Width, currentY, tableWidth - col1Width, rowHeight,
                 m_dataProvider->getSn(), QColor(240, 240, 240));
        currentY += rowHeight;

        // Промежуток
        drawCell(startX, currentY, col1Width, rowHeight, "Промежуток", QColor(220, 220, 220), true);
        const QString period = "с " + m_dataProvider->getLogStartTimeString() + " по " + m_dataProvider->getLogEndTimeString();
        drawCell(startX + col1Width, currentY, tableWidth - col1Width, rowHeight, period, QColor(240, 240, 240));
        currentY += rowHeight;

        // Заголовки столбцов
        drawCell(startX, currentY, col1Width, rowHeight, "Дата/время", QColor(180, 180, 180), true);
        drawCell(startX + col1Width, currentY, col2Width, rowHeight, "T,°С", QColor(180, 180, 180), true);
        drawCell(startX + col1Width + col2Width, currentY, col3Width, rowHeight, "Нарушение", QColor(180, 180, 180), true);
        drawCell(startX + col1Width + col2Width + col3Width, currentY, col4Width, rowHeight, "Контроль", QColor(180, 180, 180), true);
        currentY += rowHeight;

        // Норма
        drawCell(startX, currentY, col1Width, rowHeight, "Норма", QColor(220, 220, 220), true);
        const QString norm = "с " +
                             QString::number(m_dataProvider->getControlRangeLower(Sensors::TemperatureIn), 'f', 1) +
                             " до " +
                             QString::number(m_dataProvider->getControlRangeUpper(Sensors::TemperatureIn), 'f', 1);
        drawCell(startX + col1Width, currentY, tableWidth - col1Width, rowHeight, norm, QColor(240, 240, 240));
        currentY += rowHeight + 5;
    } else {
        // Только заголовки столбцов для последующих страниц

        // Заголовки столбцов
        drawCell(startX, currentY, col1Width, rowHeight, "Дата/время", QColor(180, 180, 180), true);
        drawCell(startX + col1Width, currentY, col2Width, rowHeight, "T,°С", QColor(180, 180, 180), true);
        drawCell(startX + col1Width + col2Width, currentY, col3Width, rowHeight, "Нарушение", QColor(180, 180, 180), true);
        drawCell(startX + col1Width + col2Width + col3Width, currentY, col4Width, rowHeight, "Контроль", QColor(180, 180, 180), true);
        currentY += rowHeight + 5;
    }
}

void PdfExporterSi3k::drawTablePage(QPainter &painter)
{
    painter.save();
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const int pageWidth = m_writer->width();
    const int pageHeight = m_writer->height();
    const int marginLeft = 50;
    const int marginRight = 50;
    const int usableWidth = pageWidth - marginLeft - marginRight;

    const int col1Width = usableWidth * 0.35;
    const int col2Width = usableWidth * 0.20;
    const int col3Width = usableWidth * 0.22;
    const int col4Width = usableWidth * 0.23;
    const int tableWidth = col1Width + col2Width + col3Width + col4Width;
    const int startX = marginLeft + (usableWidth - tableWidth) / 2;

    QFont headerFont("Arial", 9, QFont::Bold);
    QFont cellFont("Arial", 8);

    auto drawCell = [&](int x, int y, int w, int h, const QString &text,
                        const QColor &bgColor, bool bold = false,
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

    const int rowHeight = 40;
    int currentY = 30;

    // Всегда рисуем полный заголовок на первой странице таблицы
    drawTableHeader(painter, currentY, true);

    const int bottomMargin = 50;
    int dataRowCount = 0;
    const auto logData = m_dataProvider->getLogData();

    for (const auto &entry : logData) {
        if (currentY + rowHeight > pageHeight - bottomMargin) {
            m_writer->newPage();
            currentY = 30;

            // На новой странице рисуем полный заголовок или только заголовки столбцов
            drawTableHeader(painter, currentY, m_headerIncluded);
        }

        QColor rowColor = (dataRowCount % 2 == 0) ? QColor(255, 255, 255) : QColor(240, 240, 245);
        QString dateTime = QDateTime::fromSecsSinceEpoch(entry.timestamp).toString("dd.MM.yy hh:mm");
        drawCell(startX, currentY, col1Width, rowHeight, dateTime, rowColor);

        QString tempStr = QString::number(entry.tempCIn, 'f', 1);
        if (entry.isInspectionPoint) {
            tempStr = "|" + tempStr + "|";
        }
        QColor tempColor = rowColor;
        if (entry.tooCold) tempColor = QColor(200, 220, 255);
        else if (entry.tooHot) tempColor = QColor(255, 200, 200);
        drawCell(startX + col1Width, currentY, col2Width, rowHeight, tempStr, tempColor);

        QString violation = (entry.tooCold || entry.tooHot) ? "Да" : "Нет";
        QColor violationColor = (entry.tooCold || entry.tooHot) ? QColor(255, 220, 220) : rowColor;
        drawCell(startX + col1Width + col2Width, currentY, col3Width, rowHeight, violation, violationColor);

        drawCell(startX + col1Width + col2Width + col3Width, currentY, col4Width, rowHeight, "Да", rowColor);

        currentY += rowHeight;
        dataRowCount++;
    }

    painter.restore();

    // Прикрепление XLSX файла, если он существует. ExportManager builds both the
    // table's and this PDF's output path from the same model/serial/log-period
    // inputs (see ExportManager::buildDescriptiveOutputPath()) -- the table's path
    // is therefore always this PDF's own m_filePath with the extension swapped, not
    // a separately-tracked value.
    const QFileInfo pdfInfo(m_filePath);
    const QString xlsxName = pdfInfo.completeBaseName() + ".xlsx";
    const QString xlsxPath = pdfInfo.path() + "/" + xlsxName;
    QFile file(xlsxPath);
    if (file.open(QFile::ReadOnly)) {
        m_writer->addFileAttachment(xlsxName, file.readAll());
        file.close();
        qDebug() << "XLSX file attached to PDF: " << xlsxPath;
    } else {
        qDebug() << "Could not open xlsx file for attachment: " << xlsxPath;
    }
}