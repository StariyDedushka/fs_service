#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QtSql/QSqlDatabase>
#include <QFile>
#include <QTime>
#include <QtSql/QSqlQuery>
#include "deviceinfostorage.h"
#include "logging.h"

class DatabaseManager : public QObject {
    Q_OBJECT

public:
    DatabaseManager();
    ~DatabaseManager();
    void saveData(const QVector<QVariant>& data);
    QVariant loadData(const QDateTime& time);
    QVariant loadData(int temperature);
    void saveData(QVariant data);

public slots:
    void onDataRequested();

signals:
    void errorOccured();
    void dataLoaded();

private:
    bool connectToDb();
    bool initDb();
    bool dbExists();

    QSqlQuery& prepareQuery(const QString& query);
    QSqlDatabase db;
    QString connectionName;
    DeviceInfoStorage *storage;
};

#endif
