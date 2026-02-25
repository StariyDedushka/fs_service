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
    QSqlQuery rangesTable(db);
    temperatureTable.prepare("CREATE TABLE IF NOT EXISTS temperature("
                             "timestamp INTEGER NOT NULL PRIMARY KEY, "
                             "temperature REAL NOT NULL, "
                             "outofbounds INTEGER)");

    rangesTable.prepare("CREATE TABLE IF NOT EXISTS ranges("
                             "id INTEGER NOT NULL PRIMARY KEY, "
                             "rangeFrom INTEGER NOT NULL, "
                             "rangeTo INTEGER NOT NULL)");

    if(!temperatureTable.exec()) {
        Logger::logError("Couldn't create table: " + temperatureTable.lastError().text().toStdString());
        return false;
    }
    if(!rangesTable.exec()) {
        Logger::logError("Couldn't create table: " + rangesTable.lastError().text().toStdString());
        return false;
    }
    return true;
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

    QSqlQuery ranges(db);
    ranges.prepare("SELECT rangeFrom, rangeTo FROM ranges");
    if(!ranges.exec()) {
        Logger::logError("Failed to load control range values");
        return {};
    }
    ranges.next();
    int rangeFrom = ranges.value(0).toInt();
    int rangeTo = ranges.value(1).toInt();
    Logger::logInfo(QString("Control ranges loaded: from: %1; to: %2").arg(rangeFrom).arg(rangeTo).toStdString());
    storage->setControlRange({rangeFrom, rangeTo});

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
    decimateToSize(out);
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
    QSqlQuery rangesQuery(db);  // явно передаём соединение
    query.prepare("INSERT INTO temperature (temperature, timestamp, outofbounds) VALUES (?, ?, ?)");

    rangesQuery.prepare("INSERT INTO ranges (rangeFrom, rangeTo) VALUES (?, ?)");
    rangesQuery.bindValue(0, storage->getControlRangeLower());
    rangesQuery.bindValue(1, storage->getControlRangeUpper());
    Logger::logInfo(QString("Inserting control ranges data to DB. rangeLower: %1, rangeUpper: %2")
                            .arg(storage->getControlRangeLower())
                            .arg(storage->getControlRangeUpper()).toStdString());
    if(!rangesQuery.exec()) {
        Logger::logError("Failed to insert: " + query.lastError().text().toStdString());
        db.rollback();
    }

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

    // Remove anomalies that have a modulus too high
    const float threshold = 40.0f;

    data.erase(std::remove_if(data.begin(), data.end(),
                              [threshold](const Data::LogPoint& point) {
                                  return qAbs(point.tempC) > threshold;
                              }), data.end());

    Logger::logInfo("After filtering: " + std::to_string(data.size()) + " records remain");
}

void DatabaseManager::decimateToSize(QVector<Data::LogPoint>& data) {
    int targetSize = 300;
    int decimationRate = data.size() / targetSize;
    if(decimationRate == 0)
        return;
    for(int i = data.size() - 1; i >= 0; i--) {
        if(i % decimationRate != 0)
            data.remove(i);
    }
}
