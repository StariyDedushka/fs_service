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
    Q_PROPERTY(int entries READ getEntriesCount NOTIFY entriesCountChanged)
    Q_PROPERTY(double dataStart READ getDataStart WRITE setDataStart NOTIFY dataPeriodChanged)
    Q_PROPERTY(double dataEnd READ getDataEnd WRITE setDataEnd NOTIFY dataPeriodChanged)


public:
    DatabaseManager();
    ~DatabaseManager();
    QVector<Data::LogPoint> loadAllData();
    // QVector<Data::LogPoint> loadAllData(double start, double end);
    QString getDb() { return connectionName; }
    int getEntriesCount() { return entries; }
    double getDataStart() { return dataStart; }
    double getDataEnd() { return dataEnd; }

public slots:
    Q_INVOKABLE void setDataStart(double start);
    Q_INVOKABLE void setDataEnd(double end);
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
    void entriesCountChanged(int entries);
    void dataPeriodChanged();

private:

    void filterRecords(QVector<Data::LogPoint>& data);
    void cutRecords(const QVector<Data::LogPoint>& data);
    void connectToDb();
    int calculateTimeScaling();
    int entries;
    double dataStart = 0;
    double dataEnd = 1;
    quint64 timeStart;
    quint64 trueTimeStart;
    QString connectionName;
    DeviceInfoStorage *storage;
};

#endif
