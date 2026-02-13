#include "databasemanager.h"

DatabaseManager::DatabaseManager()
    : storage(DeviceInfoStorage::instance()) {

    if(!dbExists())
        initDb();
    connectToDb();
}

bool DatabaseManager::initDb() {
    QSqlQuery temperatureTable("CREATE TABLE IF NOT EXISTS temperature("
                               "id int not null primary key"
                               "temperature float"
                               "timestamp string"
                               "outofbounds bool"
                               "tempSpike bool);");
    if(!temperatureTable.exec()) {
        Logger::logError("Couldn't create database temperature table");
        db.close();
        return false;
    }
    Logger::logInfo("Created table with name: temperature");
    return true;
}

bool DatabaseManager::connectToDb() {
    connectionName =  "fs_service.db";
    db.addDatabase("QSQLITE");
    db.setDatabaseName(connectionName);
    if(db.open()) {
        Logger::logInfo("Connected to database with name " + connectionName.toStdString());
        return true;
    } else {
        Logger::logInfo("Couldn't connect to database with name " + connectionName.toStdString());
        return false;
    }
}

bool DatabaseManager::dbExists() {
    QFileInfo db_file("fs_service.db");
    if(db_file.exists()) {
        Logger::logInfo("Database file already exists");
        return true;
    } else {
        Logger::logWarning("Couldn't find existing database file");
        return false;
    }
}

QVariant DatabaseManager::loadData(const QDateTime& time) {

    QSqlQuery query("SELECT (time) FROM timestamp "
              "VALUES (:time)");
    query.bindValue(0, time.toString("dd.mm.yyyy hh:mm"));
    query.exec();
    return query.value(0).toUInt();
}

QVariant DatabaseManager::loadData(int temperature) {

    QSqlQuery query("SELECT (temp) FROM temperature "
              "VALUES (:temp)");
    query.bindValue(0, temperature);
    query.exec();
    return query.value(0).toString();
}

void DatabaseManager::saveData(const QVector<QVariant>& data) {
    QSqlQuery* q;
    if(data.size() > 0) {
        for(int i = 0; i < data.size(); i++) {
            q = &prepareQuery("INSERT INTO temperature (temperature, tempSpike, outofbounds) "
                         "VALUES (:temperature, :tempSpike, :outofbounds");
            if(i % 3 == 0)
                q->bindValue(0, data[i]);  // temperature
            if(i % 3 == 1)
                q->bindValue(1, data[i]);  // temperature spike (sudden change)
            if(i % 3 == 2)
                q->bindValue(2, data[i]);  // temperature Out Of Bounds
        }
    q->exec();
    } else {
        Logger::logError("Couldn't save data: input is empty");
        return;
    }
}

QSqlQuery& DatabaseManager::prepareQuery(const QString& query) {
    static QMap<QString, QSqlQuery> queries;
    if(!queries.contains(query))
        queries[query].prepare(query);
    return queries[query];
}
