#include "databasemanager.h"

DatabaseManager::DatabaseManager(QObject* parent)
    : QObject(parent)
{
    connectionName = "fs_service_connection";
    QSqlDatabase::addDatabase("QSQLITE", connectionName);
}

DatabaseManager::~DatabaseManager() {
    QSqlDatabase::database(connectionName).close();
}

void DatabaseManager::connectToDb(const QString& dbName) {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if (db.isOpen())
        db.close();
    db.setDatabaseName(dbName);
    if (!db.open()) {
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
    db.setDatabaseName(QDateTime::currentDateTime().toString("dd-MM-yy-hh-mm-ss").append(".db"));
    db.open();
    initDb();
    emit dbListChanged();
}

QStringList DatabaseManager::getDbList() {
    QDir dir(".");
    QStringList result;
    Logger::logInfo("Getting existing databases list...");
    for (const QFileInfo& file : dir.entryInfoList()) {
        if (file.fileName().contains(".db")) {
            result.append(file.fileName());
            Logger::logInfo(QString("Existing database found: %1").arg(file.fileName()).toStdString());
        }
    }
    return result;
}

bool DatabaseManager::initDb() {
    Logger::logInfo("DB init started");
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery temperatureTable(db);
    QSqlQuery deviceTable(db);
    temperatureTable.prepare("CREATE TABLE IF NOT EXISTS temperature("
                             "timestamp INTEGER NOT NULL PRIMARY KEY, "
                             "temperature REAL NOT NULL, "
                             "outofbounds INTEGER)");
    deviceTable.prepare("CREATE TABLE IF NOT EXISTS device("
                        "id INTEGER NOT NULL PRIMARY KEY, "
                        "rangeFrom INTEGER NOT NULL, "
                        "rangeTo INTEGER NOT NULL, "
                        "devicename TEXT NOT NULL)");
    if (!temperatureTable.exec()) {
        Logger::logError("Couldn't create table: " + temperatureTable.lastError().text().toStdString());
        return false;
    }
    if (!deviceTable.exec()) {
        Logger::logError("Couldn't create table: " + deviceTable.lastError().text().toStdString());
        return false;
    }
    return true;
}

QVector<Data::LogPoint> DatabaseManager::loadAllData() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);
    query.prepare("SELECT temperature, timestamp, outofbounds FROM temperature ORDER BY timestamp");
    if (!query.exec()) {
        Logger::logError("Failed to load data: " + query.lastError().text().toStdString());
        return {};
    }

    QSqlQuery check(db);
    check.exec("SELECT COUNT(*) FROM temperature");
    if (check.next())
        Logger::logInfo("Records in DB:" + QString::number(check.value(0).toInt()).toStdString());
    entries = check.value(0).toInt();

    QSqlQuery timeCheck(db);
    timeCheck.prepare("SELECT timestamp FROM temperature ORDER BY timestamp");
    if (!timeCheck.exec()) {
        Logger::logError("Failed to load time control point: " + query.lastError().text().toStdString());
        return {};
    }
    timeCheck.next();
    trueTimeStart = timeCheck.value(0).toULongLong();

    QSqlQuery device(db);
    device.prepare("SELECT rangeFrom, rangeTo, devicename FROM device");
    if (!device.exec()) {
        Logger::logError("Failed to load device info values");
        return {};
    }
    device.next();
    int rangeFrom = device.value(0).toInt();
    int rangeTo = device.value(1).toInt();
    QString name = device.value(2).toString();
    Logger::logInfo(QString("Device info loaded: ranges:\nfrom: %1; to: %2\nname: %3")
                        .arg(rangeFrom)
                        .arg(rangeTo)
                        .arg(name)
                        .toStdString());

    emit deviceChanged(name);
    if (activeStorage) {
        activeStorage->setControlRange({rangeFrom, rangeTo});
        activeStorage->setModelDevice(name);
    } else {
        Logger::logError("No active storage selected! Aborting read from DB");
        return {};
    }

    QVector<Data::LogPoint> out;
    int i = 0;
    quint64 timeEnd = 0;
    while (query.next()) {
        Data::LogPoint point;
        point.tempC = query.value(0).toFloat();
        point.timestamp = query.value(1).toULongLong();
        point.outofbounds = query.value(2).toBool();
        if (i++ == 0) {
            timeStart = trueTimeStart + entries * dataStart * 60;
            timeEnd = trueTimeStart + entries * 60 * dataEnd;
            Logger::logInfo("Time start point converted from string: "
                            + QDateTime::fromSecsSinceEpoch(timeStart)
                                  .toString("dd.MM.yyyy hh:mm").toStdString());
        }
        if (point.timestamp > timeStart && point.timestamp < timeEnd)
            out.append(point);
    }
    decimateToSize(out);
    Logger::logInfo("Loaded " + std::to_string(out.size()) + " records");
    return out;
}

void DatabaseManager::setActiveStorage(IInfoStorage* storage) {
    activeStorage = storage;
    Logger::logInfo("Set new active storage for DB");
}

void DatabaseManager::saveData(QVector<Data::LogPoint> data) {
    if (!activeStorage) {
        Logger::logError("No active storage in saveData, aborting");
        return;
    }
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

    QSqlQuery rangesQuery(db);
    rangesQuery.prepare("INSERT INTO device (rangeFrom, rangeTo, devicename) VALUES (?, ?, ?)");
    rangesQuery.bindValue(0, activeStorage->getControlRangeLower());
    rangesQuery.bindValue(1, activeStorage->getControlRangeUpper());
    rangesQuery.bindValue(2, activeStorage->getModelDevice());
    Logger::logInfo(QString("Inserting device info: ranges:\nlower %1, upper: %2\ndevice name: %3")
                        .arg(activeStorage->getControlRangeLower())
                        .arg(activeStorage->getControlRangeUpper())
                        .arg(activeStorage->getModelDevice())
                        .toStdString());
    if (!rangesQuery.exec()) {
        Logger::logError("Failed to insert device info: " + rangesQuery.lastError().text().toStdString());
        db.rollback();
        return;
    }

    QSqlQuery query(db);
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
    const float threshold = 40.0f;
    data.erase(std::remove_if(data.begin(), data.end(),
                              [threshold](const Data::LogPoint& point) {
                                  return qAbs(point.tempC) > threshold;
                              }), data.end());
    Logger::logInfo("After filtering: " + std::to_string(data.size()) + " records remain");
}

void DatabaseManager::decimateToSize(QVector<Data::LogPoint>& data) {
    const int targetSize = 300;
    int decimationRate = data.size() / targetSize;
    if (decimationRate == 0)
        return;
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
}
