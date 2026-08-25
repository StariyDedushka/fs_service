#include "databridge.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <algorithm>

DataBridge::DataBridge(QObject *parent)
    : QObject(parent)
{
    m_valueRanges = QVariantMap{
        {"temperature", QVariantMap{{"lower", -10}, {"upper", 40}}},
        {"humidity", QVariantMap{{"lower", 0}, {"upper", 100}}}
    };
    // Same nested shape as m_valueRanges above -- previously m_lastRanges was a flat
    // {lower,upper} map holding only the temperature control range, so the chart
    // never had anything to draw a humidity control-range band from. See
    // onControlRangeReady() and temp_chart.js's buildDatasets()/updateChart().
    m_lastRanges = QVariantMap{
        {"temperature", QVariantMap{{"lower", 0}, {"upper", 0}}},
        {"humidity", QVariantMap{{"lower", 0}, {"upper", 0}}}
    };
}



QVariantMap DataBridge::buildChartData(const ProcessedLogBatch& data)
{
    QVariantList labels;
    QVariantList temperatures;
    QVariantList humidities;
    QVariantList temperaturesOut;
    QVariantList humiditiesOut;

    for (const auto& point : data) {
        QString label = QDateTime::fromSecsSinceEpoch(point.timestamp)
                            .toString("dd.MM.yyyy hh:mm");
        labels.append(label);
        temperatures.append(point.tempCIn);
        humidities.append(point.humidityIn);
        temperaturesOut.append(point.tempCOut);
        humiditiesOut.append(point.humidityOut);
    }


    QVariantMap result;
    result["labels"] = labels;
    result["temperature"] = temperatures;
    result["humidity"] = humidities;
    // Internal (tempCIn/humidityIn) are the only series the interactive chart showed
    // until now; external (tempCOut/humidityOut) are already decoded on every LogPoint
    // but were discarded here — now forwarded too, for the chart's per-variable
    // visibility toggles (see chart-datasets.js's *Out dataset configs).
    result["temperatureOut"] = temperaturesOut;
    result["humidityOut"] = humiditiesOut;
    result["inspections"] = m_inspections;

    return result;
}

void DataBridge::updateValueRanges(const QVector<Data::LogPoint>& data)
{
    if (data.isEmpty()) return;

    double minTemp = data.first().tempCIn;
    double maxTemp = data.first().tempCIn;
    double minHum = data.first().humidityIn;
    double maxHum = data.first().humidityIn;

    // Span both internal and external columns — the chart's external-sensor toggles
    // (temperatureOut/humidityOut) share the same axes as internal, so the axis range
    // needs to fit whichever series ends up visible, not just internal.
    for (const auto& point : data) {
        minTemp = std::min({minTemp, (double)point.tempCIn, (double)point.tempCOut});
        maxTemp = std::max({maxTemp, (double)point.tempCIn, (double)point.tempCOut});
        minHum = std::min({minHum, (double)point.humidityIn, (double)point.humidityOut});
        maxHum = std::max({maxHum, (double)point.humidityIn, (double)point.humidityOut});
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
    // Mirrors the chart's own dataset choices (Температура/Влажность use the
    // *In readings, see chart-datasets.js) -- the *Out ranges aren't shown as a
    // band here for the same reason the *Out series themselves are opt-in via the
    // chart's checkboxes, not part of this always-on band.
    if (type == Sensors::TemperatureIn) {
        m_lastRanges["temperature"] = QVariantMap{{"lower", lower}, {"upper", upper}};
    } else if (type == Sensors::HumidityIn) {
        m_lastRanges["humidity"] = QVariantMap{{"lower", lower}, {"upper", upper}};
    } else {
        return;
    }
    emit controlRangesUpdated(m_lastRanges);
}

void DataBridge::onInspectionsReady(const QVector<Data::Inspection>& data) {
    Logger::logInfo("Data bridge received inspections data, size: " + QString::number(data.size()));
    for(auto& point : data) {
        QVariant start = QVariant::fromValue( point.timeStart);
        QVariant end = QVariant::fromValue(point.timeEnd);
        m_inspections.append(start);
        m_inspections.append(end);
    }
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
        base64Data = base64Data.mid(22); }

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