#include "databasemanager.h"

DatabaseManager::DatabaseManager()
    : storage(DeviceInfoStorage::instance()) {
    connectionName = "fs_service_connection";
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", connectionName);
}


DatabaseManager::~DatabaseManager() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    db.close();
}

void DatabaseManager::connectToDb(const QString& dbName) {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if(db.isOpen())
        db.close();
    db.setDatabaseName(dbName);
    if(!db.open()) {
        Logger::logError(QString("Couldn't open database with name %1").arg(dbName).toStdString());
        return;
    }
    Logger::logInfo("Selected database " + dbName.toStdString());
    emit dbChanged(dbName);
}

void DatabaseManager::onConnectStarted() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    db.close();
    db.setDatabaseName(QString(QDateTime::currentDateTime().toString("dd-MM-yy-hh-mm-ss").append(".db")));
    db.open();
    initDb();
}

QStringList DatabaseManager::getDbList() {
    QDir dir(".");
    QFileInfoList files = dir.entryInfoList();
    QStringList result;
    QVariantList dbnames;

    Logger::logInfo("Getting existing databases list...");
    for(const QFileInfo &file : files)
        if(file.fileName().contains(".db")) {
            result.append(file.fileName());
            Logger::logInfo(QString("Existing database found: %1").arg(file.fileName()).toStdString());
        }

    // emit dbListChanged(result);
    return result;
}


bool DatabaseManager::initDb() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery temperatureTable(db);
    temperatureTable.prepare("CREATE TABLE IF NOT EXISTS temperature("
                             "id INTEGER NOT NULL PRIMARY KEY, "
                             "temperature REAL NOT NULL, "
                             "outofbounds INTEGER)");
    if(!temperatureTable.exec()) {
        Logger::logError("Couldn't create table: " + temperatureTable.lastError().text().toStdString());
        return false;
    }
    return true;
}

void DatabaseManager::onDataRequested() {

}

Data::LogPoint DatabaseManager::loadData(int temperature) {

    QSqlQuery query("SELECT (temp) FROM temperature "
              "VALUES (?)");
    query.bindValue(0, temperature);
    query.exec();
    Data::LogPoint out;
    // out.timestamp = query.value(0).toDateTime();
    out.tempC = query.value(1).toFloat();
    out.amount = query.value(2).toUInt();
    out.outofbounds = query.value(3).toBool();
    return out;
}

QVector<Data::LogPoint> DatabaseManager::loadAllData() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);
    query.prepare("SELECT temperature, outofbounds FROM temperature ORDER BY id");

    if(!query.exec()) {
        Logger::logError("Failed to load data: " + query.lastError().text().toStdString());
        return {};
    }
    QSqlQuery check(db);
    check.exec("SELECT COUNT(*) FROM temperature");
    if(check.next()) {
        Logger::logInfo("Records in DB:" + QString::number(check.value(0).toInt()).toStdString());
    }

    QVector<Data::LogPoint> out;
    while(query.next()) {
        Data::LogPoint point;
        // point.timestamp = QDateTime::fromString(query.value(0).toString(), Qt::ISODate);
        point.tempC = query.value(0).toFloat();
        point.outofbounds = query.value(1).toBool();
        out.append(point);
    }

    Logger::logInfo("Loaded " + std::to_string(out.size()) + " records");
    return out;
}

void DatabaseManager::saveData(const QVector<Data::LogPoint>& data) {
    if(data.isEmpty()) {
        Logger::logError("Couldn't save data: input is empty");
        return;
    }
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if(!db.isOpen())
        Logger::logError("Database is not open");

    db.transaction();
    QSqlQuery query("INSERT INTO temperature (temperature, outofbounds) "
        "VALUES (?, ?)");

    for(const auto& point : data) {
        for(int i = 0; i < point.amount; i++) {
            // query.bindValue(0, point.timestamp.toString(Qt::ISODate));
            query.bindValue(0, point.tempC);
            query.bindValue(1, point.outofbounds);
        }

        if(!query.exec()) {
            Logger::logError(QString("Failed to insert data: point[%1, %2, %3]")
            // .arg(point.timestamp.toString(Qt::ISODate))
            .arg(point.tempC)
            .arg(point.amount)
            .arg(point.outofbounds).toStdString());
            // Logger::logError(query.lastError().text().toStdString());
            // Logger::logError(db.lastError().text().toStdString());
            qDebug() << query.lastError().text();
            qDebug() << db.lastError().text();
        }
        if(!db.commit()) {
            db.rollback();
            Logger::logError("DB transaction failed!");
        }
    }
}

QSqlQuery& DatabaseManager::prepareQuery(const QString& query) {
    // QSqlDatabase db = QSqlDatabase::database(connectionName);
    // static QMap<QString, QSqlQuery> queries;
    // if(!queries.contains(query)) {
    //     queries[query] = QSqlQuery(db);
    //     queries[query].prepare(query);
    // }
    // return queries[query];
}
