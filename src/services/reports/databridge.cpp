// databridge.cpp
#include "databridge.h"

DataBridge::DataBridge(QObject *parent, DatabaseManager* db, DeviceInfoDispatcher *storage)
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
    // emit dataUpdated(result);
    return result;

}

QVariantMap DataBridge::getControlRanges() {
    if (!storage) return {};
    IInfoStorage* active = storage->activeStorage();
    if (!active) return {};

    int lower = active->getControlRangeLower("temperature");
    int upper = active->getControlRangeUpper("temperature");

    // in case that data is not loaded
    if (lower == 0 && upper == 0) return {};

    QVariantMap result;
    result["lower"] = lower;
    result["upper"] = upper;
    emit controlRangesUpdated(result);
    return result;
}

void DataBridge::onDbChanged()
{
    QVariantMap data = getChartData();
    emit dataUpdated(data);

    QVariantMap ranges = getControlRanges();
    if (!ranges.isEmpty())
        emit controlRangesUpdated(ranges);
}
