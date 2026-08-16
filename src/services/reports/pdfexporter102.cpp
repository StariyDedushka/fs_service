#include "pdfexporter102.h"
#include <QPainter>
#include <QImage>
#include <QPdfWriter>
#include <QPageSize>
#include <QPageLayout>
#include <QDebug>

PdfExporter102::PdfExporter102(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractPdfExporter(dataProvider, parent)
{
}

void PdfExporter102::createPdf()
{
    if (!m_dataProvider) {
        qWarning("PdfExporter102: data provider is null");
        emit generationError();
        return;
    }

    QPdfWriter writer(m_filePath);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(96);

    QPainter painter(&writer);

    const int pageWidth = painter.viewport().width();

    // Заголовок
    QFont titleFont("Arial", 24, QFont::Bold);
    painter.setFont(titleFont);
    painter.drawText(QRect(0, 0, pageWidth, 200), Qt::AlignHCenter, createHeader());

    // Изображение (если есть)
    QImage image(":/path/to/image.png");
    if (!image.isNull()) {
        QImage scaled = image.scaledToWidth(pageWidth, Qt::SmoothTransformation);
        painter.drawImage(QPoint(0, 900), scaled);
    }

    // Тело
    QFont bodyFont("Arial", 12);
    painter.setFont(bodyFont);
    QString bodyText =
        "Это основной текст документа. Здесь может быть любое содержимое: "
        "описание, данные, результаты. Qt автоматически выводит текст в "
        "указанном прямоугольнике.";
    QRect bodyRect(0, 250, pageWidth, 600);
    painter.drawText(bodyRect, Qt::AlignLeft | Qt::TextWordWrap, bodyText);

    painter.end();

    openPDF(m_filePath);
    emit generated();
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