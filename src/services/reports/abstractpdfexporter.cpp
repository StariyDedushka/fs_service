// abstractpdfexporter.cpp
#include "abstractpdfexporter.h"
#include <QPdfWriter>
#include <QPainter>
#include <QPageSize>
#include <QPageLayout>
#include <QFont>
#include <QFontMetrics>
#include <QPen>
#include <QBrush>
#include <QDebug>
#include <algorithm>

namespace {
// Mirrors src/ui/qml/AppTheme.qml's palette — C++ can't reach the QML singleton, so
// the report's modernized look keeps its own copy of the same token values. Keep in
// sync with AppTheme.qml if that palette changes.
const QColor kSurfaceMuted(0xf5, 0xf5, 0xf7);
const QColor kBorder(0xdc, 0xde, 0xe1);
const QColor kAccent(0x0a, 0x7e, 0xe0);
const QColor kTextPrimary(0x1d, 0x1d, 0x1f);
const QColor kTextSecondary(0x6e, 0x6e, 0x73);
}

// 102/212 standard report: landscape, three report-metadata fields evenly spread
// across the top, device identity block (model/sensor/SN/next calibration date) +
// signature, title, the two chart images stacked and height-compressed to fit, and
// no statistics section (explicitly out of scope for these two devices; Si3k keeps
// its own separate, richer report untouched).
void AbstractPdfExporter::drawStandardReport(const QString &filePath)
{
    if (!m_dataProvider) {
        qWarning("AbstractPdfExporter: data provider is null");
        emit generationError();
        return;
    }

    QPdfWriter writer(filePath);
    constexpr int dpi = 300;
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageOrientation(QPageLayout::Landscape);
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(dpi);

    QPainter painter(&writer);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int pageWidth = painter.viewport().width();
    int y = 40;

    // --- Header: Местоположение / Организация / Ответственное лицо, evenly spread
    // across the full page width (each centered within its own third). ---
    {
        const int thirdWidth = pageWidth / 3;
        QRect col0(0, y, thirdWidth, 0);
        QRect col1(thirdWidth, y, thirdWidth, 0);
        QRect col2(2 * thirdWidth, y, pageWidth - 2 * thirdWidth, 0);

        QFont labelFont("Arial", 10, QFont::Bold);
        painter.setFont(labelFont);
        painter.setPen(kTextSecondary);
        int labelHeight = painter.fontMetrics().height();
        col0.setHeight(labelHeight); col1.setHeight(labelHeight); col2.setHeight(labelHeight);
        painter.drawText(col0, Qt::AlignHCenter, QStringLiteral("МЕСТОПОЛОЖЕНИЕ ИЗДЕЛИЯ"));
        painter.drawText(col1, Qt::AlignHCenter, QStringLiteral("ОРГАНИЗАЦИЯ"));
        painter.drawText(col2, Qt::AlignHCenter, QStringLiteral("ОТВЕТСТВЕННОЕ ЛИЦО"));
        y += labelHeight + 12;

        QFont valueFont("Arial", 12);
        painter.setFont(valueFont);
        painter.setPen(kTextPrimary);
        int valueHeight = painter.fontMetrics().height();
        QRect val0(0, y, thirdWidth, valueHeight);
        QRect val1(thirdWidth, y, thirdWidth, valueHeight);
        QRect val2(2 * thirdWidth, y, pageWidth - 2 * thirdWidth, valueHeight);
        painter.drawText(val0, Qt::AlignHCenter, m_dataProvider->getLocation());
        painter.drawText(val1, Qt::AlignHCenter, m_dataProvider->getCompany());
        painter.drawText(val2, Qt::AlignHCenter, m_dataProvider->getResponsible());
        y += valueHeight + 20;

        painter.setPen(QPen(kBorder, 1));
        painter.drawLine(0, y, pageWidth, y);
        y += 70;
    }

    // --- Device identity block (left) + signature (right): Изделие / Датчик
    // (internal/external checkbox) / Серийный № / Следующая поверка — matches the
    // sample report's device-info block. ---
    {
        QFont fieldLabelFont("Arial", 11, QFont::Bold);
        QFont fieldValueFont("Arial", 11);
        const int blockStartY = y;

        auto drawField = [&](const QString &label, const QString &value) {
            painter.setFont(fieldLabelFont);
            painter.setPen(kTextPrimary);
            painter.drawText(QPoint(0, y), label);
            int labelWidth = painter.fontMetrics().horizontalAdvance(label);
            painter.setFont(fieldValueFont);
            painter.setPen(kTextSecondary);
            painter.drawText(QPoint(labelWidth + 10, y), value);
            y += painter.fontMetrics().height() + 30;
        };

        drawField(QStringLiteral("Изделие:"),
                  QStringLiteral("гигрометр ТМФЦ %1").arg(m_dataProvider->getModelDevice()));

        // Датчик: [x] внутренний   [ ] внешний — each checkbox+label group's width is
        // measured before placing the next one, so the two groups can't overlap
        // regardless of font metrics (the original fixed-offset version could).
        {
            painter.setFont(fieldLabelFont);
            painter.setPen(kTextPrimary);
            const QString label = QStringLiteral("Датчик:");
            painter.drawText(QPoint(0, y), label);
            int labelWidth = painter.fontMetrics().horizontalAdvance(label);
            int cbSize = static_cast<int>(painter.fontMetrics().height() * 0.6);
            int cbY = y - cbSize + 4;
            bool external = m_dataProvider->getIsExternalSensor();

            auto drawCheckbox = [&](int x, bool checked, const QString &text) -> int {
                painter.setPen(QPen(kBorder, 2));
                painter.setBrush(checked ? QBrush(kAccent) : Qt::NoBrush);
                painter.drawRoundedRect(QRect(x, cbY, cbSize, cbSize), 3, 3);
                if (checked) {
                    painter.setPen(QPen(Qt::white, 2));
                    painter.drawLine(QPoint(x + qRound(cbSize * 0.2), cbY + qRound(cbSize * 0.5)),
                                      QPoint(x + qRound(cbSize * 0.45), cbY + qRound(cbSize * 0.8)));
                    painter.drawLine(QPoint(x + qRound(cbSize * 0.45), cbY + qRound(cbSize * 0.8)),
                                      QPoint(x + qRound(cbSize * 0.8), cbY + qRound(cbSize * 0.2)));
                }
                painter.setFont(fieldValueFont);
                painter.setPen(kTextSecondary);
                painter.drawText(QPoint(x + cbSize + 10, y), text);
                return x + cbSize + 10 + painter.fontMetrics().horizontalAdvance(text);
            };

            int x1 = labelWidth + 20;
            int afterFirst = drawCheckbox(x1, !external, QStringLiteral("внутренний"));
            int x2 = afterFirst + 50;
            drawCheckbox(x2, external, QStringLiteral("внешний"));

            y += painter.fontMetrics().height() + 30;
        }

        drawField(QStringLiteral("Серийный №"), m_dataProvider->getSn());
        {
            QString calibration = m_dataProvider->getNextCalibrationDate();
            drawField(QStringLiteral("Следующая поверка"),
                      calibration.isEmpty() ? QStringLiteral("-") : calibration);
        }

        // Signature, right-aligned, top-anchored to the block's first row — left with
        // real room above the line to actually sign in, not just a label-sized gap.
        {
            painter.setFont(fieldLabelFont);
            painter.setPen(kTextPrimary);
            const QString sigLabel = QStringLiteral("Подпись");
            int sigLabelWidth = painter.fontMetrics().horizontalAdvance(sigLabel);
            painter.drawText(QPoint(pageWidth - sigLabelWidth, blockStartY), sigLabel);
            int lineY = blockStartY + painter.fontMetrics().height() + 130;
            painter.setPen(QPen(kBorder, 1));
            painter.drawLine(pageWidth - 260, lineY, pageWidth, lineY);
        }

        y += 40;
    }

    // --- Title + period — word-wrapped, sized to fit rather than a fixed box a long
    // date range could overflow. ---
    {
        QFont titleFont("Arial", 14, QFont::DemiBold);
        painter.setFont(titleFont);
        painter.setPen(kTextPrimary);
        QString title = QStringLiteral("Графическое представление данных за %1 - %2")
                             .arg(m_dataProvider->getLogStartTimeString(), m_dataProvider->getLogEndTimeString());
        QRect bounds = painter.fontMetrics().boundingRect(
            QRect(0, 0, pageWidth, 300), Qt::AlignHCenter | Qt::TextWordWrap, title);
        painter.drawText(QRect(0, y, pageWidth, bounds.height() + 10),
                          Qt::AlignHCenter | Qt::TextWordWrap, title);
        y += bounds.height() + 45;
    }

    // --- Charts: temperature (fixed -40..70°C) above humidity (fixed 0..100%),
    // matching the sample report — vertically compressed (scaled to fit an even
    // share of the page's remaining height, not to full width) so both fit on one
    // page in landscape without a stats section to push onto a second. ---
    {
        const int pageHeight = painter.viewport().height();
        constexpr int bottomMargin = 40;
        constexpr int footnoteReserve = 40;
        constexpr int cardPadding = 20;
        constexpr int gap = 26;

        int availableHeight = pageHeight - y - footnoteReserve - bottomMargin;
        int chartSlot = std::max(60, (availableHeight - gap) / 2);

        auto scaleToFit = [&](const QImage &img, int maxWidth, int maxHeight) -> QImage {
            if (img.isNull() || img.width() <= 0 || img.height() <= 0)
                return QImage();
            double scale = std::min(double(maxWidth) / img.width(), double(maxHeight) / img.height());
            int w = std::max(1, static_cast<int>(img.width() * scale));
            int h = std::max(1, static_cast<int>(img.height() * scale));
            return img.scaled(w, h, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        };

        auto drawCard = [&](const QImage &image) {
            QImage scaled = scaleToFit(image, pageWidth - 2 * cardPadding, chartSlot - cardPadding);
            if (scaled.isNull())
                return;
            // Card hugs the scaled image rather than always spanning the full page
            // width — the source chart image's own aspect ratio (matched to this
            // layout via ChartExportView.qml's size) usually fills most of the width
            // once height-constrained, but hugging avoids a wide empty gutter if it
            // doesn't (e.g. an unusually short/tall real dataset).
            int cardWidth = scaled.width() + 2 * cardPadding;
            int cardHeight = scaled.height() + cardPadding;
            QRect cardRect((pageWidth - cardWidth) / 2, y, cardWidth, cardHeight);
            painter.setPen(Qt::NoPen);
            painter.setBrush(kSurfaceMuted);
            painter.drawRoundedRect(cardRect, 12, 12);
            painter.drawImage(QPoint((pageWidth - scaled.width()) / 2, y + cardPadding / 2), scaled);
            y += cardHeight + gap;
        };

        drawCard(m_temperatureChartImage);
        drawCard(m_humidityChartImage);
    }

    // Standing legend for the charts' upper/lower control-range reference lines —
    // present in the sample report regardless of dataset, kept verbatim.
    {
        QFont footnoteFont("Arial", 9);
        painter.setFont(footnoteFont);
        painter.setPen(kTextSecondary);
        painter.drawText(QPoint(0, y), QStringLiteral("* К.В. - контроль верхний; К.Н. - контроль нижний."));
    }

    painter.end();
    openPDF(filePath);
    emit generated();
}
