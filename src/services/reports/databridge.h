// databridge.h
#ifndef DATABRIDGE_H
#define DATABRIDGE_H

#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <QtSql/QSqlQuery>
#include "databasemanager.h"
#include <QDateTime>
#include "data_structures.h"

class DataBridge : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit DataBridge(QObject *parent = nullptr, DatabaseManager* db = nullptr, DeviceInfoStorage* storage = nullptr);

public slots:
    QVariantMap getChartData();
    QVariantMap getControlRanges();
    void onDbChanged();
signals:
    void dataUpdated(const QVariantMap &data);
    void controlRangesUpdated(const QVariantMap &data);

private:
    DatabaseManager* db;
    DeviceInfoStorage *storage;
};

#endif
