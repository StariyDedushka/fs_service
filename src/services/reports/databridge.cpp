// databridge.cpp
#include "databridge.h"

DataBridge::DataBridge(QObject *parent, DatabaseManager* db)
    : QObject(parent)
    , db(db) {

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

void DataBridge::onDbChanged() {
    getChartData();
}
