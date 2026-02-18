#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QtSql/QSqlDatabase>
#include <QFile>
#include <QTime>
#include <QtSql/QSqlQuery>
#include "deviceinfostorage.h"
#include "logging.h"
#include "data_structures.h"
#include <QtSql/QSqlError>

class DatabaseManager : public QObject {
    Q_OBJECT
    QML_ELEMENT


public:
    DatabaseManager();
    ~DatabaseManager();
    Data::LogPoint loadData(int temperature);
    QVector<Data::LogPoint> loadAllData();
    QString getDb() { return connectionName; }

public slots:
    void onDataRequested();
    void saveData(const QVector<Data::LogPoint>& data);
    Q_INVOKABLE void connectToDb(const QString& dbName);
    bool initDb();
    void onConnectStarted();
    Q_INVOKABLE QStringList getDbList();
    // void onDbChanged(const QString& dbName);

signals:
    void errorOccured();
    void dataLoaded();
    void dbChanged(const QString& dbName);

private:

    QSqlQuery& prepareQuery(const QString& query);
    void connectToDb();
    QString connectionName;
    DeviceInfoStorage *storage;
};

#endif
