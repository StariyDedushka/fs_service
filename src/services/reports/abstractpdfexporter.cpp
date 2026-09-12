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
#include <QDate>
#include <QTime>
#include <QDateTime>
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

void AbstractPdfExporter::drawHeaderBlock(QPainter &painter, int pageWidth, int &y)
{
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
}

// 102/212 standard report: landscape, header block (see drawHeaderBlock()), title,
// the two chart images stacked and height-compressed to fit, and no statistics
// section (explicitly out of scope for these two devices; Si3k keeps its own
// separate, richer report untouched).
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

    drawHeaderBlock(painter, pageWidth, y);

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

namespace {
// Journal sampling rule: two fixed manual-check times per calendar day (08:00 and
// 20:00), matching the reference report this was built from (see Требование #17,
// docs/customer-corrections-analysis.md) -- a printed twice-daily reading form, the
// same paradigm as e.g. cold-chain/pharma storage logs. For each day the log
// spans, the nearest actual log entry to each target time is shown; a slot with
// nothing within kJournalToleranceSecs of its target is left blank rather than
// showing a misleadingly-distant reading. The tolerance is half the 12-hour
// spacing between the two daily targets, so each log entry can only ever "claim"
// whichever of the two slots it's actually closer to.
//
// NOT independently verified against the customer's own reference tool's exact
// output byte-for-byte -- the boundary rows right at the start/end of a log period
// are the ones most likely to disagree if its actual rule differs from this one.
// See the reply this was built from for the specific discrepancy found while
// reverse-engineering the sample PDFs.
constexpr qint64 kJournalToleranceSecs = 6 * 3600;
}

// Deliberately doesn't emit generated()/generationError() or call openPDF(): this
// is always invoked as a second, supplementary step right after
// drawStandardReport() already has (see PdfExporter102/212::createPdf()), which
// already surfaces exactly one success popup/sound and opens exactly one PDF
// per "Generate Report" click -- doing the same here a second time would fire that
// popup/sound twice and pop a second PDF viewer window for one user action. The
// journal file is still written in full; it just lands quietly next to the main
// report instead of separately announcing itself.
void AbstractPdfExporter::drawJournalReport(const QString &filePath)
{
    if (!m_dataProvider) {
        qWarning("AbstractPdfExporter::drawJournalReport: data provider is null");
        return;
    }

    const auto data = m_dataProvider->getLogData();
    if (data.isEmpty()) {
        qWarning("AbstractPdfExporter::drawJournalReport: no log data, skipping");
        return;
    }

    QPdfWriter writer(filePath);
    constexpr int dpi = 300;
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageOrientation(QPageLayout::Portrait);
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(dpi);

    QPainter painter(&writer);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const int pageWidth = painter.viewport().width();
    const int pageHeight = painter.viewport().height();
    int y = 40;

    drawHeaderBlock(painter, pageWidth, y);

    // --- Title + period ---
    {
        QFont titleFont("Arial", 16, QFont::DemiBold);
        painter.setFont(titleFont);
        painter.setPen(kTextPrimary);
        painter.drawText(QRect(0, y, pageWidth, 50), Qt::AlignCenter,
                          QStringLiteral("Журнал регистрации температуры и влажности"));
        y += 55;

        QFont periodFont("Arial", 12);
        painter.setFont(periodFont);
        painter.setPen(kTextSecondary);
        const QString period = QStringLiteral("%1 - %2")
                                    .arg(m_dataProvider->getLogStartTimeString(), m_dataProvider->getLogEndTimeString());
        painter.drawText(QRect(0, y, pageWidth, 40), Qt::AlignCenter, period);
        y += 60;
    }

    // --- Compute the twice-daily rows ---
    const bool external = m_dataProvider->getIsExternalSensor();
    const QDateTime firstTs = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(data.first().timestamp));
    const QDateTime lastTs = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(data.last().timestamp));

    struct Row { QDate date; QString time; QString temp; QString humid; };
    QVector<Row> rows;
    const QList<QTime> targets = {QTime(8, 0), QTime(20, 0)};
    for (QDate d = firstTs.date(); d <= lastTs.date(); d = d.addDays(1)) {
        for (const QTime &targetTime : targets) {
            const qint64 targetSecs = QDateTime(d, targetTime).toSecsSinceEpoch();

            qint64 bestDiff = -1;
            const Data::LogPoint *best = nullptr;
            for (const auto &point : data) {
                const qint64 diff = qAbs(static_cast<qint64>(point.timestamp) - targetSecs);
                if (bestDiff < 0 || diff < bestDiff) {
                    bestDiff = diff;
                    best = &point;
                }
            }

            Row row;
            row.date = d;
            row.time = targetTime.toString("hh:mm");
            if (best && bestDiff <= kJournalToleranceSecs) {
                const double temp = external ? best->tempCOut : best->tempCIn;
                const double humid = external ? best->humidityOut : best->humidityIn;
                row.temp = QString::number(temp, 'f', 1).replace('.', ',');
                row.humid = QString::number(humid, 'f', 1).replace('.', ',');
            }
            rows.append(row);
        }
    }

    // --- Table: Дата | Время | T,°C | Rh,% | Примечание -- Примечание deliberately
    // left blank (a printed form field for a manual remark), matching the reference
    // report exactly. Дата is only drawn on the first of each day's two rows, with a
    // slightly heavier separator line between days, and the pair shares one zebra
    // shade -- same "clean, good-looking" light-shading paradigm as this app's own
    // xlsx table exports (see ExportTable212::initTable()'s even/odd row colors),
    // just grouped by day instead of by single row since each day is one logical
    // record here.
    {
        const int colDate = static_cast<int>(pageWidth * 0.20);
        const int colTime = static_cast<int>(pageWidth * 0.15);
        const int colTemp = static_cast<int>(pageWidth * 0.18);
        const int colHumid = static_cast<int>(pageWidth * 0.18);
        const int colNote = pageWidth - colDate - colTime - colTemp - colHumid;
        const int colX[5] = {0, colDate, colDate + colTime, colDate + colTime + colTemp,
                              colDate + colTime + colTemp + colHumid};
        const int colW[5] = {colDate, colTime, colTemp, colHumid, colNote};
        const char *headers[5] = {"Дата", "Время", "T, °C", "Rh, %", "Примечание"};

        QFont headerFont("Arial", 11, QFont::Bold);
        QFont cellFont("Arial", 11);
        const int rowHeight = static_cast<int>(painter.fontMetrics().height() * 1.8) + 20;
        constexpr int bottomMargin = 60;

        auto drawColumnHeader = [&]() {
            painter.setFont(headerFont);
            painter.setPen(Qt::NoPen);
            painter.setBrush(kBorder);
            painter.drawRect(QRect(0, y, pageWidth, rowHeight));
            painter.setPen(kTextPrimary);
            for (int c = 0; c < 5; ++c) {
                painter.drawText(QRect(colX[c], y, colW[c], rowHeight), Qt::AlignCenter,
                                  QString::fromUtf8(headers[c]));
            }
            y += rowHeight;
        };

        drawColumnHeader();

        for (int i = 0; i < rows.size(); ++i) {
            // Two rows (08:00/20:00) per day -- keep a pair together rather than
            // splitting it across a page break.
            if (i % 2 == 0 && y + rowHeight * 2 > pageHeight - bottomMargin) {
                writer.newPage();
                y = 40;
                drawColumnHeader();
            }

            const Row &row = rows.at(i);
            const bool dayShade = (i / 2) % 2 == 1;
            painter.setPen(Qt::NoPen);
            painter.setBrush(dayShade ? kSurfaceMuted : Qt::white);
            painter.drawRect(QRect(0, y, pageWidth, rowHeight));

            painter.setPen(QPen(kBorder, 1));
            for (int c = 0; c <= 5; ++c) {
                int x = c < 5 ? colX[c] : pageWidth - 1;
                painter.drawLine(x, y, x, y + rowHeight);
            }
            painter.drawLine(0, y, pageWidth, y);
            painter.drawLine(0, y + rowHeight, pageWidth, y + rowHeight);

            painter.setFont(cellFont);
            painter.setPen(kTextPrimary);
            if (i % 2 == 0) {
                painter.drawText(QRect(colX[0], y, colW[0], rowHeight), Qt::AlignCenter,
                                  row.date.toString("dd.MM.yyyy"));
            }
            painter.drawText(QRect(colX[1], y, colW[1], rowHeight), Qt::AlignCenter, row.time);
            painter.setPen(row.temp.isEmpty() ? kTextSecondary : kTextPrimary);
            painter.drawText(QRect(colX[2], y, colW[2], rowHeight), Qt::AlignCenter, row.temp);
            painter.drawText(QRect(colX[3], y, colW[3], rowHeight), Qt::AlignCenter, row.humid);
            // colX[4] (Примечание) intentionally left blank.

            y += rowHeight;
        }
    }

    painter.end();
}
