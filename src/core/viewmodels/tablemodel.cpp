#include "tablemodel.h"

TableModel::TableModel(QObject *parent) {

}

bool TableModel::insertRows(int row, int count, const QModelIndex& parent) {
    return true;
}

bool TableModel::insertColumns(int column, int count, const QModelIndex& parent) {
    return true;
}

bool TableModel::removeRows(int row, int count, const QModelIndex& parent) {
    return true;
}

bool TableModel::removeColumns(int column, int count, const QModelIndex& parent) {
    return true;
}

void TableModel::row_clicked() {

}

void TableModel::save() {

}

void TableModel::load() {

}

int TableModel::rowCount(const QModelIndex& parent) const {
    return -1;
}

int TableModel::columnCount(const QModelIndex& parent) const {
    return -1;
}
QVariant TableModel::data(const QModelIndex& index, int role) const {
    return QVariant("text");
}

bool TableModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    return false;
}
