#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QtSql/QSqlDatabase>
#include <QFile>
#include <QTime>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlError>
#include "iinfostorage.h"
#include "logging.h"
#include "data_structures.h"

class DatabaseManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QStringList dbList READ getDbList NOTIFY dbListChanged);
    Q_PROPERTY(int entries READ getEntriesCount NOTIFY entriesCountChanged)
    Q_PROPERTY(double dataStart READ getDataStart WRITE setDataStart NOTIFY dataPeriodChanged)
    Q_PROPERTY(double dataEnd READ getDataEnd WRITE setDataEnd NOTIFY dataPeriodChanged)

public:
    explicit DatabaseManager(QObject* parent = nullptr);
    ~DatabaseManager();
    QVector<Data::LogPoint> loadAllData();
    QString getDb() { return connectionName; }
    int getEntriesCount() { return entries; }
    double getDataStart() { return dataStart; }
    double getDataEnd() { return dataEnd; }

public slots:
    Q_INVOKABLE void setDataStart(double start);
    Q_INVOKABLE void setDataEnd(double end);
    void saveData(QVector<Data::LogPoint> data);
    Q_INVOKABLE void connectToDb(const QString& dbName);
    bool initDb();
    void onConnectStarted();
    Q_INVOKABLE QStringList getDbList();
    void setActiveStorage(IInfoStorage* storage);

signals:
    void errorOccured();
    void dataLoaded();
    void dbChanged(const QString& dbName);
    void dbListChanged();
    void entriesCountChanged(int entries);
    void dataPeriodChanged();
    void deviceChanged(const QString& device);

private:
    void filterRecords(QVector<Data::LogPoint>& data);
    void decimateToSize(QVector<Data::LogPoint>& data);

    IInfoStorage* activeStorage = nullptr;
    int entries = 0;
    double dataStart = 0;
    double dataEnd = 1;
    quint64 timeStart = 0;
    quint64 trueTimeStart = 0;
    QString connectionName;
};

#endif
