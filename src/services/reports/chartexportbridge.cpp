// chartexportbridge.cpp
#include "chartexportbridge.h"
#include <QDebug>

ChartExportBridge::ChartExportBridge(QObject *parent)
    : QObject(parent)
{
}

void ChartExportBridge::requestChart(const QString &variable, const QVariantList &labels,
                                      const QVariantList &values, double rangeMin, double rangeMax,
                                      double controlLower, double controlUpper)
{
    emit renderRequested(variable, labels, values, rangeMin, rangeMax, controlLower, controlUpper);
}

void ChartExportBridge::deliverImage(const QString &variable, const QString &base64Png)
{
    QString base64Data = base64Png;
    if (base64Data.startsWith(QStringLiteral("data:image/png;base64,")))
        base64Data = base64Data.mid(22);

    QByteArray imageBytes = QByteArray::fromBase64(base64Data.toLatin1());
    if (imageBytes.isEmpty()) {
        qWarning("ChartExportBridge: failed to decode delivered image for '%s'", qPrintable(variable));
        emit imageReady(variable, QImage());
        return;
    }

    QImage image;
    image.loadFromData(imageBytes, "PNG");
    emit imageReady(variable, image);
}
