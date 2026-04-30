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

    void onLogDataReady(const QVector<Data::LogPoint>& data);
    void onControlRangeReady(Sensors::ReadingType type, int lower, int upper);

signals:
    void dataUpdated(const QVariantMap &data);
    void controlRangesUpdated(const QVariantMap &data);
    void saveChartRequested();

private:
    QVariantMap m_lastChartData;
    QVariantMap m_lastRanges;
    QVariantMap m_valueRanges;

    static QVariantMap buildChartData(const QVector<Data::LogPoint>& data);
    void updateValueRanges(const QVector<Data::LogPoint>& data);
};

#endif