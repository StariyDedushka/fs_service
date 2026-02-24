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

int DatabaseManager::calculateTimeScaling() {
    // int totalMinutes = entries;
    // QDateTime endTime;
    // endTime = startTime.addSecs(60 * entries);
}

void DatabaseManager::setDataStart(double start) {
    dataStart = start;
    emit dataPeriodChanged();
}

void DatabaseManager::setDataEnd(double end) {
    dataEnd = end;
    emit dataPeriodChanged();
}


void DatabaseManager::onConnectStarted() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    db.close();
    db.setDatabaseName(QString(QDateTime::currentDateTime().toString("dd-MM-yy-hh-mm-ss").append(".db")));
    db.open();
    initDb();
    emit dbListChanged();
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
    Logger::logInfo("DB init started");
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery temperatureTable(db);
    temperatureTable.prepare("CREATE TABLE IF NOT EXISTS temperature("
                             "timestamp INTEGER NOT NULL PRIMARY KEY, "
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

QVector<Data::LogPoint> DatabaseManager::loadAllData() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);
    query.prepare("SELECT temperature, timestamp, outofbounds FROM temperature ORDER BY timestamp");

    if(!query.exec()) {
        Logger::logError("Failed to load data: " + query.lastError().text().toStdString());
        return {};
    }
    QSqlQuery check(db);
    check.exec("SELECT COUNT(*) FROM temperature");
    if(check.next()) {
        Logger::logInfo("Records in DB:" + QString::number(check.value(0).toInt()).toStdString());
    }
    entries = check.value(0).toInt();
    QSqlQuery timeCheck(db);
    timeCheck.prepare("SELECT timestamp FROM temperature ORDER BY timestamp");
    if(!timeCheck.exec()) {
        Logger::logError("Failed to load time control point: " + query.lastError().text().toStdString());
        return {};
    }
    timeCheck.next();
    trueTimeStart = timeCheck.value(0).toULongLong();

    QVector<Data::LogPoint> out;
    int i = 0;
    quint64 timeEnd = 0;
    while(query.next()) {
        Data::LogPoint point;
        point.tempC = query.value(0).toFloat();
        point.timestamp = query.value(1).toULongLong();
        point.outofbounds = query.value(2).toBool();
        if(i++ == 0) {
            timeStart = trueTimeStart + entries * dataStart * 60;
            timeEnd = trueTimeStart + entries * 60 * dataEnd;
            Logger::logInfo("Time start point converted from string: "
                            + QDateTime::fromSecsSinceEpoch(timeStart)
                             .toString("dd.MM.yyyy hh:mm").toStdString());
        }
        if(point.timestamp > timeStart && point.timestamp < timeEnd) {
            out.append(point);
        }
    }
    // filterRecords(out); // clean up invalid/out of range data
    Logger::logInfo("Loaded " + std::to_string(out.size()) + " records");
    return out;
}

void DatabaseManager::saveData(QVector<Data::LogPoint> data) {
    if (data.isEmpty()) {
        Logger::logError("Couldn't save data: input is empty");
        return;
    }
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if (!db.isOpen()) {
        Logger::logError("Database is not open");
        return;
    }
    filterRecords(data);
    db.transaction();
    QSqlQuery query(db);  // явно передаём соединение
    query.prepare("INSERT INTO temperature (temperature, timestamp, outofbounds) VALUES (?, ?, ?)");

    for (const auto& point : data) {
            query.bindValue(0, point.tempC);
            query.bindValue(1, point.timestamp);
            query.bindValue(2, point.outofbounds);
            if (!query.exec()) {
                Logger::logError("Failed to insert: " + query.lastError().text().toStdString());
                db.rollback();
                return;
            }
        }
    db.commit();
}

void DatabaseManager::filterRecords(QVector<Data::LogPoint>& data) {
    if (data.isEmpty()) return;

    // Удаляем выбросы: температуры, которые слишком отличаются от среднего
    const float threshold = 35.0f;  // отклонение от среднего, настройте под ваши данные

    data.erase(std::remove_if(data.begin(), data.end(),
                              [threshold](const Data::LogPoint& point) {
                                  return qAbs(point.tempC) > threshold;  // ✅ Сравниваем с отклонением от среднего
                              }), data.end());

    Logger::logInfo("After filtering: " + std::to_string(data.size()) + " records remain");
}

void DatabaseManager::cutRecords(const QVector<Data::LogPoint>& data) {
    QVector<Data::LogPoint> newData;
    for(int i = 0; i < data.size(); i++) {
        if(i > qRound(data.size() * dataStart) || i < qRound(data.size() * dataEnd)) {
            newData.push_back(data.at(i));
        }
    }
}
