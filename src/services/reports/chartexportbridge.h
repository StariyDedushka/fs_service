// chartexportbridge.h
#ifndef CHARTEXPORTBRIDGE_H
#define CHARTEXPORTBRIDGE_H

#include <QObject>
#include <QVariantList>
#include <QImage>
#include <QtQml/qqmlregistration.h>

/**
 * @brief Drives the hidden export-only chart rendering surface (ChartExportView.qml)
 * used to produce the two fixed-range chart images the 102/212 PDF report embeds.
 *
 * Sibling to DataBridge, not a replacement — DataBridge stays exactly as it is for
 * ChartsPage.qml's live interactive chart. Kept structurally separate so PDF
 * generation never depends on ChartsPage's UI/live state: this bridge talks to its
 * own dedicated QWebEngineView instance (loading the same qrc:/charts/page.html /
 * temp_chart.js), not the one ChartsPage.qml shows on screen.
 *
 * Same WebChannel request/response shape as DataBridge's saveChartImage flow:
 * requestChart() is called directly by ExportManager (same thread, no queuing needed)
 * and re-emitted as renderRequested() for the QML-side WebChannel proxy to forward to
 * JS; JS renders the requested single-series fixed-range chart and calls back
 * deliverImage() once html2canvas has produced the PNG, which decodes it and emits
 * imageReady() for ExportManager to pick up.
 */
class ChartExportBridge : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit ChartExportBridge(QObject *parent = nullptr);

public slots:
    // variable is "temperature" or "humidity". labels/values are parallel arrays,
    // same shape as DataBridge::buildChartData()'s output. rangeMin/rangeMax are the
    // fixed (not data-computed) axis bounds the sample report uses (-40..70 / 0..100).
    // controlLower/controlUpper are the actual configured control-range boundary
    // values (not the axis scale) -- drawn as dashed lines, matching the interactive
    // chart's upper/lower bound datasets. Equal to 0/0 means "no range to draw" (the
    // same convention ChartsPage.qml/temp_chart.js's hasHumidityRange() already uses
    // for a model with no control range on that variable, e.g. si3k's humidity).
    void requestChart(const QString &variable, const QVariantList &labels,
                       const QVariantList &values, double rangeMin, double rangeMax,
                       double controlLower, double controlUpper);
    // Called from QML/JS once the requested chart has been captured.
    void deliverImage(const QString &variable, const QString &base64Png);

signals:
    void renderRequested(const QString &variable, const QVariantList &labels,
                          const QVariantList &values, double rangeMin, double rangeMax,
                          double controlLower, double controlUpper);
    void imageReady(const QString &variable, const QImage &image);
};

#endif // CHARTEXPORTBRIDGE_H
