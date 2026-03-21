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
    QSqlQuery log_valuesTable(db);
    QSqlQuery deviceTable(db);
    QString model = activeStorage->getModelDevice();
    Logger::logInfo(QString("Received device model from storage before creating a database: %1").arg(model).toStdString());
    if(model == "si3k") {
        Logger::logInfo("Creating si3k log_values table");
        log_valuesTable.prepare("CREATE TABLE IF NOT EXISTS log_values("
                             "timestamp INTEGER NOT NULL PRIMARY KEY, " // measured value timestamp
                             "temperature REAL NOT NULL, "              // log_values value
                             "outofbounds INTEGER)");                   // is log_values outside of control range? bool

        deviceTable.prepare("CREATE TABLE IF NOT EXISTS device("
                            "id INTEGER NOT NULL PRIMARY KEY, "
                            "fwversion INTEGER NOT NULL, "          // firmware version
                            "sn INTEGER NOT NULL, "                 // serial number
                            "tempRangeFrom INTEGER NOT NULL, "      // temp control range minimum
                            "tempRangeTo INTEGER NOT NULL, "        // temp control range maximum
                            "interval INTEGER NOT NULL, "        // temp control range maximum
                            "devicename TEXT NOT NULL)");           // device model
    } else if(model == "1xx") {
        log_valuesTable.prepare("CREATE TABLE IF NOT EXISTS log_values("
                            "timestamp INTEGER NOT NULL PRIMARY KEY, " // measured value timestamp
                            "temperature REAL NOT NULL, "              // log_values value
                            "hum REAL NOT NULL, "                 // hum value
                            "outofbounds INTEGER)");                   // are log_values outside of control range? bool

        deviceTable.prepare("CREATE TABLE IF NOT EXISTS device("
                            "id INTEGER NOT NULL PRIMARY KEY, "
                            "fwversion INTEGER NOT NULL, "          // firmware version
                            "devicename TEXT NOT NULL, "           // device model
                            "sn INTEGER NOT NULL, "                 // serial number
                            "interval INTEGER NOT NULL, "           // interval between measurements
                            "tempRangeFrom INTEGER NOT NULL, "      // temp control range minimum
                            "tempRangeTo INTEGER NOT NULL, "        // temp control range maximum
                            "humRangeFrom REAL NOT NULL, "          // humidity control range minimum
                            "humRangeTo REAL NOT NULL)");            // humidity control range maximum
    }
    if (!log_valuesTable.exec()) {
        Logger::logError("Couldn't create log_values table: " + log_valuesTable.lastError().text().toStdString());
        return false;
    }
    if (!deviceTable.exec()) {
        Logger::logError("Couldn't create device info table: " + deviceTable.lastError().text().toStdString());
        return false;
    }
    return true;
}

QVector<Data::LogPoint> DatabaseManager::loadDataSi3k(long trueTimeStart, int entries, int timeStep) {
    QSqlDatabase db = QSqlDatabase::database(connectionName);

    QSqlQuery device(db);
    device.prepare("SELECT tempRangeFrom, tempRangeTo FROM device");
    if (!device.exec()) {
        Logger::logError("Failed to load device info log_values");
        return {};
    }
    device.next();
    int tempRangeFrom = device.value(0).toInt();
    int tempRangeTo = device.value(1).toInt();
    Logger::logInfo(QString("Device info loaded: ranges:\nfrom: %1; to: %2")
                            .arg(tempRangeFrom)
                            .arg(tempRangeTo)
                            .toStdString());

    if (activeStorage) {
        activeStorage->setControlRange("temperature", tempRangeFrom, tempRangeTo);
    }

    QSqlQuery query(db);
    query.prepare("SELECT temperature, timestamp, outofbounds FROM log_values ORDER BY timestamp");
    if (!query.exec()) {
        Logger::logError("Failed to load data: " + query.lastError().text().toStdString());
        return {};
    }
    Logger::logInfo(QString("entries: %1, timeStep: %2, dataStart: %3, dataEnd: %4")
                        .arg(entries).arg(timeStep).arg(dataStart).arg(dataEnd).toStdString());
    int i = 0;
    QVector<Data::LogPoint> out;
    long timeEnd = 0;
    while (query.next()) {
        Data::LogPoint point;
        point.tempC = query.value(0).toFloat();
        point.timestamp = query.value(1).toULongLong();
        point.outofbounds = query.value(2).toBool();
        if (i++ == 0) {
            quint64 totalDuration = (quint64)entries * timeStep * 60;
            timeStart = trueTimeStart + totalDuration * dataStart;
            timeEnd   = trueTimeStart + totalDuration * dataEnd;
            Logger::logInfo(QString("timeStart: %1, timeEnd: %2")
                                .arg(QDateTime::fromSecsSinceEpoch(timeStart).toString("dd.MM.yyyy hh:mm:ss"))
                                .arg(QDateTime::fromSecsSinceEpoch(timeEnd).toString("dd.MM.yyyy hh:mm:ss"))
                                .toStdString());
            Logger::logInfo("Time start point read from db: "
                            + QDateTime::fromSecsSinceEpoch(timeStart)
                                  .toString("dd.MM.yyyy hh:mm").toStdString());
            Logger::logInfo("Time end point read from db: "
                            + QDateTime::fromSecsSinceEpoch(timeEnd)
                                  .toString("dd.MM.yyyy hh:mm").toStdString());
        }
        // Logger::logInfo(QString("Loaded point timestamp: %1")
        //                 .arg(QDateTime::fromSecsSinceEpoch(point.timestamp)
        //                 .toString("dd.MM.yyyy hh:mm")).toStdString());
        if (point.timestamp >= timeStart && point.timestamp <= timeEnd)
            out.append(point);
    }
    return out;
}

QVector<Data::LogPoint> DatabaseManager::loadData1xx(long trueTimeStart, int entries, int timeStep) {
    QSqlDatabase db = QSqlDatabase::database(connectionName);

    QSqlQuery device(db);
    device.prepare("SELECT tempRangeFrom, tempRangeTo, humRangeFrom, humRangeTo FROM device");
    if (!device.exec()) {
       Logger::logError("Failed to load device info log_values");
        return {};
    }
    device.next();
    int tempRangeFrom = device.value(0).toInt();
    int tempRangeTo = device.value(1).toInt();
    int humRangeFrom = device.value(2).toInt();
    int humRangeTo = device.value(3).toInt();

    Logger::logInfo(QString("Device info loaded: ranges:\nfrom: %1; to: %2")
                            .arg(tempRangeFrom)
                            .arg(tempRangeTo)
                            .toStdString());

    if (activeStorage) {
        activeStorage->setControlRange("temperature", tempRangeFrom, tempRangeTo);
        activeStorage->setControlRange("humidity", humRangeFrom, humRangeTo);
    }

    QSqlQuery query(db);
    query.prepare("SELECT temperature, humidity, timestamp, outofbounds FROM log_values ORDER BY timestamp");
    if (!query.exec()) {
        Logger::logError("Failed to load data: " + query.lastError().text().toStdString());
        return {};
    }

    int i = 0;
    long timeEnd = 0;
    QVector<Data::LogPoint> out;
    while (query.next()) {
        Data::LogPoint point;
        point.tempC = query.value(0).toFloat();
        point.humidity = query.value(1).toFloat();
        point.timestamp = query.value(2).toULongLong();
        point.outofbounds = query.value(3).toBool();
        if (i++ == 0) {
            quint64 totalDuration = (quint64)entries * timeStep * 60;
            timeStart = trueTimeStart + totalDuration * dataStart;
            timeEnd   = trueTimeStart + totalDuration * dataEnd;
            Logger::logInfo("Time start point read from db: "
                            + QDateTime::fromSecsSinceEpoch(timeStart)
                                  .toString("dd.MM.yyyy hh:mm").toStdString());
            Logger::logInfo("Time end point read from db: "
                            + QDateTime::fromSecsSinceEpoch(timeEnd)
                                  .toString("dd.MM.yyyy hh:mm").toStdString());
        }
        if (point.timestamp >= timeStart && point.timestamp <= timeEnd)
            out.append(point);
    }
    return out;
}

QVector<Data::LogPoint> DatabaseManager::loadData2xx(long trueTimeStart, int entries, int timeStep) {
    return {};
}

void DatabaseManager::setDispatcher(DeviceInfoDispatcher *newDispatcher) {
    if(dispatcher == newDispatcher)
        return;
    dispatcher = newDispatcher;
}

QVector<Data::LogPoint> DatabaseManager::loadAllData() {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery query(db);
    QString model;

    QSqlQuery paramsCheck(db);
    paramsCheck.prepare("SELECT devicename, sn, fwversion FROM device");
    if (!paramsCheck.exec()) {
        Logger::logError("Failed to load device model: " + query.lastError().text().toStdString());
        return {};
    }

    paramsCheck.next();
    model = paramsCheck.value(0).toString();
    QString sn = paramsCheck.value(1).toString();
    QString fwVersion = paramsCheck.value(2).toString();

    if(dispatcher) {
        dispatcher->setActiveStorage(model);
        // activeStorage = dispatcher->getStorage(model);
    }
    Logger::logInfo(QString("Set device info:\nsn: %1\nfirmware: %2\nmodel: %3")
                            .arg(sn)
                            .arg(fwVersion)
                            .arg(model)
                            .toStdString());

    QSqlQuery timeCheck(db);
    timeCheck.prepare("SELECT timestamp FROM log_values ORDER BY timestamp");
    if (!timeCheck.exec()) {
        Logger::logError("Failed to load time control point: " + query.lastError().text().toStdString());
        return {};
    }
    timeCheck.next();
    trueTimeStart = timeCheck.value(0).toULongLong();

    QSqlQuery intervalCheck(db);
    intervalCheck.prepare("SELECT interval FROM device");
    if (!intervalCheck.exec()) {
        Logger::logError("Failed to load db interval: " + query.lastError().text().toStdString());
        return {};
    }
    intervalCheck.next();
    int timeStep = intervalCheck.value(0).toInt();

    QSqlQuery sizeCheck(db);
    sizeCheck.exec("SELECT COUNT(*) FROM log_values");
    if (sizeCheck.next())
        Logger::logInfo("Records in DB:" + QString::number(sizeCheck.value(0).toInt()).toStdString());
    entries = sizeCheck.value(0).toInt();

    QVector<Data::LogPoint> out;
    if(model == "si3k") {
        out = loadDataSi3k(trueTimeStart, entries, timeStep);
    } else if(model == "1xx") {
        out = loadData1xx(trueTimeStart, entries, timeStep);
    } else if(model == "2xx") {
        out = loadData2xx(trueTimeStart, entries, timeStep);
    } else {
        Logger::logError("No valid active device model selected! Aborting read from DB");
        return {};
    }

    decimateToSize(out);
    if(activeStorage) {
        activeStorage->setSn(sn);
        activeStorage->setFwVersion(fwVersion);
        activeStorage->setModelDevice(model);
    }
    Logger::logInfo("loadAllData returning: " + std::to_string(out.size()) + " records");
    return out;
}

void DatabaseManager::setActiveStorage(IInfoStorage* storage) {
    activeStorage = storage;
    Logger::logInfo("Set new active storage for DB");
}

void DatabaseManager::saveDataSi3k(const QVector<Data::LogPoint>& data) {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery rangesQuery(db);
    rangesQuery.prepare("INSERT INTO device (tempRangeFrom, tempRangeTo, devicename, sn, fwVersion, interval) VALUES (?, ?, ?, ?, ?, ?)");
    rangesQuery.bindValue(0, activeStorage->getControlRangeLower("temperature"));
    rangesQuery.bindValue(1, activeStorage->getControlRangeUpper("temperature"));
    rangesQuery.bindValue(2, activeStorage->getModelDevice());
    rangesQuery.bindValue(3, activeStorage->getSn());
    rangesQuery.bindValue(4, activeStorage->getFwVersion());
    rangesQuery.bindValue(5, activeStorage->getMeasureInterval());
    Logger::logInfo(QString("Inserting device info: ranges:\ntemp lower %1, temp upper: %2"
                            "\nserial: %3\nfirmware:%4\ndevice name: %5\ninterval: %6")
                            .arg(activeStorage->getControlRangeLower("temperature"))
                            .arg(activeStorage->getControlRangeUpper("temperature"))
                            .arg(activeStorage->getSn())
                            .arg(activeStorage->getFwVersion())
                            .arg(activeStorage->getModelDevice())
                            .arg(activeStorage->getMeasureInterval())
                            .toStdString());
    if (!rangesQuery.exec()) {
        Logger::logError("Failed to insert device info: " + rangesQuery.lastError().text().toStdString());
        db.rollback();
        return;
    }

    QSqlQuery query(db);
    query.prepare("INSERT INTO log_values (temperature, timestamp, outofbounds) VALUES (?, ?, ?)");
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

}

void DatabaseManager::saveData1xx(const QVector<Data::LogPoint>& data) {
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QSqlQuery rangesQuery(db);
    rangesQuery.prepare("INSERT INTO device (tempRangeFrom, tempRangeTo, humRangeFrom, humRangeTo, sn, devicename, interval) "
                        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    rangesQuery.bindValue(0, activeStorage->getControlRangeLower("temperature"));
    rangesQuery.bindValue(1, activeStorage->getControlRangeUpper("temperature"));
    rangesQuery.bindValue(2, activeStorage->getControlRangeLower("humidity"));
    rangesQuery.bindValue(3, activeStorage->getControlRangeUpper("humidity"));
    rangesQuery.bindValue(4, activeStorage->getSn());
    rangesQuery.bindValue(5, activeStorage->getModelDevice());
    rangesQuery.bindValue(6, activeStorage->getMeasureInterval());
    Logger::logInfo(QString("Inserting device info: ranges:\ntemperature lower %1, temperature upper: %2"
                            "\nhumidity lower: %3, humidity upper: %4\ndevice name: %5\ninterval: %6")
                        .arg(activeStorage->getControlRangeLower("temperature"))
                        .arg(activeStorage->getControlRangeUpper("temperature"))
                        .arg(activeStorage->getControlRangeLower("humidity"))
                        .arg(activeStorage->getControlRangeUpper("humidity"))
                        .arg(activeStorage->getModelDevice())
                        .arg(activeStorage->getMeasureInterval())
                        .toStdString());
    if (!rangesQuery.exec()) {
        Logger::logError("Failed to insert device info: " + rangesQuery.lastError().text().toStdString());
        db.rollback();
        return;
    }

    QSqlQuery query(db);
    query.prepare("INSERT INTO log_values (temperature, humidity, timestamp, outofbounds) VALUES (?, ?, ?, ?)");
    for (const auto& point : data) {
        query.bindValue(0, point.tempC);
        query.bindValue(1, point.humidity);
        query.bindValue(2, point.timestamp);
        query.bindValue(3, point.outofbounds);
        if (!query.exec()) {
            Logger::logError("Failed to insert: " + query.lastError().text().toStdString());
            db.rollback();
            return;
        }
    }

}

void DatabaseManager::saveData2xx(const QVector<Data::LogPoint>& data) {

}

void DatabaseManager::saveData(QVector<Data::LogPoint> data) {
    QString model = activeStorage->getModelDevice();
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
    if(model == "si3k")
        saveDataSi3k(data);
    else if(model == "1xx")
        saveData1xx(data);
    else if(model == "2xx")
         saveData2xx(data);
    else {
        Logger::logError("Couldn't save to database as active device model is not defined or incorrect");
        return;
    }

    db.commit();
}

void DatabaseManager::setFirstEntryTimestamp(long time) {
    trueTimeStart = time;
}

void DatabaseManager::filterRecords(QVector<Data::LogPoint>& data) {
    if (data.size() < 5) return;

    const float threshold = 10.0f;

    for (int i = data.size() - 3; i >= 2; --i) {
        float vals[5] = {
            data[i-2].tempC, data[i-1].tempC, data[i].tempC,
            data[i+1].tempC, data[i+2].tempC
        };
        std::sort(std::begin(vals), std::end(vals));

        if (qAbs(data[i].tempC - vals[2]) > threshold)
            data.removeAt(i);
    }

    Logger::logInfo("After filtering: " + std::to_string(data.size()) + " records remain");
}

void DatabaseManager::decimateToSize(QVector<Data::LogPoint>& data) {
    const float targetSize = 300.0;
    int decimationRate = qRound(data.size() / targetSize);
    if (decimationRate == 0)
        return;
    for (int i = data.size() - 1; i >= 0; i--) {
        if (i % decimationRate != 0)
            data.remove(i);
    }
    Logger::logInfo("After decimation: " + std::to_string(data.size()) + " records");
}
