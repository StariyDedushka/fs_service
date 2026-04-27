#include "databridge.h"

DataBridge::DataBridge(QObject *parent)
    : QObject(parent)
{
}

QVariantMap DataBridge::buildChartData(const QVector<Data::LogPoint>& data)
{
    QVariantList labels;
    QVariantList values;
    for (const auto& point : data) {
        labels.append(QDateTime::fromSecsSinceEpoch(point.timestamp)
                          .toString("dd.MM.yyyy hh:mm"));
        values.append(point.tempC);
    }
    return {{"labels", labels}, {"values", values}};
}

void DataBridge::onLogDataReady(const QVector<Data::LogPoint>& data)
{
    m_lastChartData = buildChartData(data);
    emit dataUpdated(m_lastChartData);
}

void DataBridge::onControlRangeReady(Sensors::ReadingType type, int lower, int upper)
{
    if (type != Sensors::TemperatureIn) return;
    m_lastRanges = {{"lower", lower}, {"upper", upper}};
    emit controlRangesUpdated(m_lastRanges);
}

// JS запрашивает данные при инициализации страницы
QVariantMap DataBridge::getChartData()
{
    return m_lastChartData;
}

QVariantMap DataBridge::getControlRanges()
{
    return m_lastRanges;
}

void DataBridge::saveChartImage(const QString &imageData) {
    qDebug() << "saveChartImage called, data size:" << imageData.size();

    if (imageData.isEmpty()) {
        qDebug() << "ERROR: Empty image data";
        return;
    }

    QString base64Data = imageData;
    if (base64Data.startsWith("data:image/png;base64,")) {
        base64Data = base64Data.mid(22);
    }

    QByteArray imageBytes = QByteArray::fromBase64(base64Data.toLatin1());
    qDebug() << "Image bytes size:" << imageBytes.size();

    if (imageBytes.isEmpty()) {
        qDebug() << "ERROR: Failed to decode base64";
        return;
    }

    // Сохраняем в несколько мест для проверки
    QStringList paths;
    paths << QCoreApplication::applicationDirPath() + "/chart.png"
          << QDir::homePath() + "/Desktop/chart.png"
          << QDir::currentPath() + "/chart.png";

    for (const QString& path : paths) {
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(imageBytes);
            file.close();
            qDebug() << "Image saved to:" << path;
        } else {
            qDebug() << "Failed to save to:" << path << "error:" << file.errorString();
        }
    }
}