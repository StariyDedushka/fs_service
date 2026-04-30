#include "databridge.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QDebug>

DataBridge::DataBridge(QObject *parent)
    : QObject(parent)
{
    m_valueRanges = QVariantMap{
        {"temperature", QVariantMap{{"lower", -5}, {"upper", 30}}},
        {"humidity", QVariantMap{{"lower", 0}, {"upper", 100}}}
    };
}

QVariantMap DataBridge::buildChartData(const QVector<Data::LogPoint>& data)
{
    QVariantList labels;
    QVariantList values;
    QVariantList temperatures;
    QVariantList humidities;

    for (const auto& point : data) {
        labels.append(QDateTime::fromSecsSinceEpoch(point.timestamp)
                          .toString("dd.MM.yyyy hh:mm"));
        values.append(point.tempC);
        temperatures.append(point.tempC);
        humidities.append(point.humidity);
    }

    QVariantMap result;
    result["labels"] = labels;
    result["values"] = values;
    result["temperature"] = temperatures;
    result["humidity"] = humidities;

    return result;
}

void DataBridge::updateValueRanges(const QVector<Data::LogPoint>& data)
{
    if (data.isEmpty()) return;

    double minTemp = data.first().tempC;
    double maxTemp = data.first().tempC;
    double minHum = data.first().humidity;
    double maxHum = data.first().humidity;

    for (const auto& point : data) {
        minTemp = qMin(minTemp, point.tempC);
        maxTemp = qMax(maxTemp, point.tempC);
        minHum = qMin(minHum, point.humidity);
        maxHum = qMax(maxHum, point.humidity);
    }

    double tempRange = qMax(maxTemp - minTemp, 5.0);
    m_valueRanges["temperature"] = QVariantMap{
        {"lower", minTemp - tempRange * 0.1},
        {"upper", maxTemp + tempRange * 0.1}
    };

    double humRange = qMax(maxHum - minHum, 10.0);
    m_valueRanges["humidity"] = QVariantMap{
        {"lower", qMax(0.0, minHum - humRange * 0.1)},
        {"upper", qMin(100.0, maxHum + humRange * 0.1)}
    };
}

void DataBridge::onLogDataReady(const QVector<Data::LogPoint>& data)
{
    m_lastChartData = buildChartData(data);
    updateValueRanges(data);
    emit dataUpdated(m_lastChartData);
}

void DataBridge::onControlRangeReady(Sensors::ReadingType type, int lower, int upper)
{
    if (type != Sensors::TemperatureIn) return;
    m_lastRanges = {{"lower", lower}, {"upper", upper}};
    emit controlRangesUpdated(m_lastRanges);
}

QVariantMap DataBridge::getChartData()
{
    return m_lastChartData;
}

QVariantMap DataBridge::getControlRanges()
{
    return m_lastRanges;
}

QVariantMap DataBridge::getValueRanges()
{
    return m_valueRanges;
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