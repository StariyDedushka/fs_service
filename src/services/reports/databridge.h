#ifndef DATABRIDGE_H
#define DATABRIDGE_H

#include <QObject>
#include <QVariantMap>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <QDateTime>
#include "data_structures.h"

class DataBridge : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit DataBridge(QObject *parent = nullptr);

public slots:
    void saveChartImage(const QString &imageData);
    QVariantMap getChartData();
    QVariantMap getControlRanges();
    QVariantMap getValueRanges();

    void onInspectionsReady(const QVector<std::pair<long, long>>& data);
    void onLogDataReady(const ProcessedLogBatch& data);
    void onControlRangeReady(Sensors::ReadingType type, int lower, int upper);

signals:
    void dataUpdated(const QVariantMap &data);
    void controlRangesUpdated(const QVariantMap &data);
    void saveChartRequested();

private:
    QVariantMap m_lastChartData;
    QVariantMap m_lastRanges;
    QVariantMap m_valueRanges;
    QVariantMap m_inspections;

    QVariantMap buildChartData(const ProcessedLogBatch& data);
    void updateValueRanges(const ProcessedLogBatch& data);
};

#endif