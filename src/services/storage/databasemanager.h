#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QtSql/QSqlDatabase>
#include <QFile>
#include <QTime>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlError>
#include "iinfostorage.h"
#include "logging.h"
#include "deviceinfodispatcher.h"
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
    void setDispatcher(DeviceInfoDispatcher *newDispatcher);
    void setFirstEntryTimestamp(long time);

signals:
    void errorOccured();
    void dataLoaded();
    void dbChanged(const QString& dbName);
    void dbListChanged();
    void entriesCountChanged(int entries);
    void dataPeriodChanged();
    void deviceChanged(const QString& device);
    void snChanged(const QString& sn);

private:
    /**
     * @brief filters record by median
     * @param input data to filter
     * @details uses median of 5 entries around an entry to check and delete anomalous entries
     */
    void filterRecords(QVector<Data::LogPoint>& data);
    /**
     * @brief decimate dataset
     * @param input data
     * @details decimates the dataset to an approximated target value by deleting entries
     */
    void decimateToSize(QVector<Data::LogPoint>& data);
    QVector<Data::LogPoint> loadDataSi3k(long trueTimeStart, int entries, int timeStep);
    QVector<Data::LogPoint> loadData1xx(long trueTimeStart, int entries, int timeStep);
    QVector<Data::LogPoint> loadData2xx(long trueTimeStart, int entries, int timeStep);

    void saveDataSi3k(const QVector<Data::LogPoint>& data);
    void saveData1xx(const QVector<Data::LogPoint>& data);
    void saveData2xx(const QVector<Data::LogPoint>& data);


    IInfoStorage* activeStorage = nullptr;
    DeviceInfoDispatcher *dispatcher = nullptr;
    int entries = 0;
    double dataStart = 0; //
    double dataEnd = 1;
    quint64 timeStart = 0;
    quint64 trueTimeStart = 0;
    QString connectionName;
};

#endif
