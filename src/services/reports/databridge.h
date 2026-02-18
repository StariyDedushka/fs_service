// databridge.h
#ifndef DATABRIDGE_H
#define DATABRIDGE_H

#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <QtSql/QSqlQuery>
#include <QFile>
#include "databasemanager.h"
#include <QDateTime>
#include "data_structures.h"

class DataBridge : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit DataBridge(QObject *parent = nullptr, DatabaseManager* db = nullptr);

public slots:
    QVariantMap getChartData();
    void onDbChanged();
signals:
    void dataUpdated(const QVariantMap &data);

private:
    DatabaseManager* db;
};

#endif
