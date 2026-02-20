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
    Q_PROPERTY(QStringList dbList READ getDbList NOTIFY dbListChanged);


public:
    DatabaseManager();
    ~DatabaseManager();
    Data::LogPoint loadData(int temperature);
    QVector<Data::LogPoint> loadAllData();
    QString getDb() { return connectionName; }
    void setDataPeriod(const QDateTime& start, const QDateTime& end);

public slots:
    void onDataRequested();
    void saveData(QVector<Data::LogPoint> data);
    Q_INVOKABLE void connectToDb(const QString& dbName);
    bool initDb();
    void onConnectStarted();
    Q_INVOKABLE QStringList getDbList();
    // void onDbChanged(const QString& dbName);

signals:
    void errorOccured();
    void dataLoaded();
    void dbChanged(const QString& dbName);
    void dbListChanged();

private:

    void filterRecords(QVector<Data::LogPoint>& data);
    void connectToDb();
    QString connectionName;
    DeviceInfoStorage *storage;
};

#endif
