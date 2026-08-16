#include "pdfexporter212.h"
#include <QPainter>
#include <QImage>
#include <QPdfWriter>
#include <QPageSize>
#include <QPageLayout>
#include <QDebug>

PdfExporter212::PdfExporter212(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractPdfExporter(dataProvider, parent)
{
}

void PdfExporter212::createPdf()
{
    if (!m_dataProvider) {
        qWarning("PdfExporter212: data provider is null");
        emit generationError();
        return;
    }

    QPdfWriter writer(m_filePath);
    constexpr int dpi = 300;
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(20, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(dpi);

    QPainter painter(&writer);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = painter.viewport().width();
    const int leftColX = 70;
    const int rightColX = 1250;
    int currentY = 60;

    // Заголовок
    QFont titleFont("Arial", 12, QFont::Bold);
    painter.setFont(titleFont);

    QString headerText = createHeader();
    const QStringList headerLines = headerText.split("\n");
    for (const QString &line : headerLines) {
        painter.drawText(QPoint(leftColX, currentY), line);
        currentY += painter.fontMetrics().height() + 60;
    }
    painter.drawText(QPoint(leftColX + 100, currentY), "Отчёт по циклу регистрации температуры");
    currentY += 60;
    painter.drawText(QPoint(leftColX + 100, currentY),
                     QString("С %1 по %2")
                         .arg(m_dataProvider->getLogStartTimeString())
                         .arg(m_dataProvider->getLogEndTimeString()));
    currentY += 54;

    // Изображение
    QImage image("chart.png");
    if (!image.isNull()) {
        int availableWidth = writer.width() - 20;
        QImage finalImage;
        if (image.width() > availableWidth) {
            finalImage = image.scaled(availableWidth,
                                      image.height() * availableWidth / image.width(),
                                      Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation);
        } else {
            finalImage = image;
        }

        if (currentY + finalImage.height() > painter.viewport().height() - 50) {
            writer.newPage();
            currentY = 30;
        }
        painter.drawImage(QPoint(30, currentY), finalImage);
        currentY += finalImage.height() + 60;
    } else {
        qDebug() << "Failed to load chart.png";
    }

    // Две колонки
    QFont nameFont("Arial", 12, QFont::Bold);
    QFont valueFont("Arial", 12);

    auto drawRow = [&](const QString &name, const QString &value) {
        if (currentY > painter.viewport().height() - 50) {
            writer.newPage();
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
    drawRow("Диапазон нормы температуры:",
            QString("%1..%2 °C")
                .arg(QString::number(m_dataProvider->getControlRangeLower(Sensors::TemperatureIn)))
                .arg(QString::number(m_dataProvider->getControlRangeUpper(Sensors::TemperatureIn))));
    drawRow("Диапазон нормы влажности:",
            QString("%1..%2 %")
                .arg(QString::number(m_dataProvider->getControlRangeLower(Sensors::HumidityIn)))
                .arg(QString::number(m_dataProvider->getControlRangeUpper(Sensors::HumidityIn))));
    drawRow("Время начала регистрации:", m_dataProvider->getLogStartTimeString());
    drawRow("Время конца регистрации:", m_dataProvider->getLogEndTimeString());
    drawRow("Суммарная длительность регистрации:", m_dataProvider->getLogDurationString());
    drawRow("", "");
    drawRow("Длительность в интервале НОРМА:", m_dataProvider->getNormTimeString());
    drawRow("Длительность ПЕРЕОХЛАЖДЕНИЯ:", m_dataProvider->getOvercoolingTimeString());
    drawRow("Длительность ПЕРЕГРЕВА:", m_dataProvider->getOverheatingTimeString());
    drawRow("Длительность НЕДОСТАТОЧНОЙ ВЛАЖНОСТИ:", m_dataProvider->getOverheatingTimeString());
    drawRow("Длительность ИЗБЫТОЧНОЙ ВЛАЖНОСТИ:", m_dataProvider->getOvercoolingTimeString());
    drawRow("Длительность ВНЕ ИНТЕРВАЛА НОРМА:", m_dataProvider->getViolationTimeString());
    drawRow("", "");
    drawRow("Максимальная температура:", QString::number(m_dataProvider->getMaxTemperature()) + " °C");
    drawRow("Минимальная температура:", QString::number(m_dataProvider->getMinTemperature()) + " °C");
    drawRow("Средняя температура:", QString::number(m_dataProvider->getAverageTemperature()) + " °C");
    drawRow("Средневзвешенная температура:", QString::number(m_dataProvider->getMedianTemperature()) + " °C");
    drawRow("Максимальная влажность:", QString::number(m_dataProvider->getMaxHumidity()) + "%");
    drawRow("Минимальная влажность:", QString::number(m_dataProvider->getMinHumidity()) + "%");
    drawRow("Средняя влажность:", QString::number(m_dataProvider->getAverageHumidity()) + "%");
    drawRow("Средневзвешенная влажность:", QString::number(m_dataProvider->getAverageWeightedHumidity()) + "%");
    drawRow("", "");
    drawRow("РЕЗУЛЬТАТ РЕГИСТРАЦИИ:", "ВСТАВИТЬ ТЕКСТ");

    currentY += 20;

    painter.end();
    openPDF(m_filePath);
    emit generated();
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