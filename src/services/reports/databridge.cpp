// databridge.cpp
#include "databridge.h"

DataBridge::DataBridge(QObject *parent, DatabaseManager* db, DeviceInfoStorage *storage)
    : QObject(parent)
    , db(db)
    , storage(storage) {

}


QVariantMap DataBridge::getChartData()
{
    QVariantMap result;
    QVariantList labels;
    QVariantList values;

    if(db) {
        QVector<Data::LogPoint> vec = db->loadAllData();
        for(int i = 0; i < vec.size(); i++) {
            labels.append(QDateTime::fromSecsSinceEpoch(vec.at(i).timestamp).toString("dd.MM.yyyy hh:mm"));
            values.append(vec.at(i).tempC);
        }
        result["labels"] = labels;
        result["values"] = values;
    } else {
        Logger::logError("DB is not defined!");
        return QVariantMap();
    }
    emit dataUpdated(result);
    return result;

}

QVariantMap DataBridge::getControlRanges() {
    QVariantMap result;
    if(storage) {
        result["lower"] = storage->getControlRangeLower();
        result["upper"] = storage->getControlRangeUpper();
    } else {
        Logger::logError("Storage is not defined!");
        return QVariantMap();
    }
    emit controlRangesUpdated(result);
    return result;
}

void DataBridge::onDbChanged() {
    getChartData();
}
