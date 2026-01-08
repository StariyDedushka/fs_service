// src/core/viewmodels/tablemodel.cpp
#include "tablemodel.h"
#include <QDebug>

TableModel::TableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    // Тестовые данные - явно создаем структуры
    RowData data1;
    data1.name = "Устройство 1";
    data1.value = "100";
    m_data.append(data1);

    RowData data2;
    data2.name = "Устройство 2";
    data2.value = "200";
    m_data.append(data2);

    RowData data3;
    data3.name = "Устройство 3";
    data3.value = "300";
    m_data.append(data3);

    qDebug() << "[TableModel] Создан, строк:" << m_data.size();
}

int TableModel::rowCount(const QModelIndex &parent) const
{
    // Для табличных моделей возвращаем 0, если parent валидный
    if (parent.isValid())
        return 0;

    return m_data.size();
}

int TableModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return 2; // Две колонки: имя и значение
}

QVariant TableModel::data(const QModelIndex &index, int role) const
{
    // Проверяем валидность индекса
    if (!index.isValid() ||
        index.row() < 0 || index.row() >= m_data.size() ||
        index.column() < 0 || index.column() >= 2) {
        return QVariant();
    }

    const RowData &row = m_data.at(index.row());

    // Обрабатываем разные роли
    if (role == Qt::DisplayRole) {
        // Для TableView: возвращаем данные для конкретной колонки
        return index.column() == 0 ? row.name : row.value;
    } else if (role == NameRole) {
        return row.name;
    } else if (role == ValueRole) {
        return row.value;
    }

    return QVariant();
}

QHash<int, QByteArray> TableModel::roleNames() const
{
    // Определяем имена ролей для QML
    QHash<int, QByteArray> roles;
    roles[Qt::DisplayRole] = "display";
    roles[NameRole] = "name";
    roles[ValueRole] = "value";
    return roles;
}

void TableModel::addItem(const QString &name, const QString &value)
{
    qDebug() << "[TableModel] Добавляем:" << name << "=" << value;

    // Начинаем вставку строки
    beginInsertRows(QModelIndex(), m_data.size(), m_data.size());

    RowData newRow;
    newRow.name = name;
    newRow.value = value;
    m_data.append(newRow);

    endInsertRows();

    // Сигнализируем об изменении количества
    emit countChanged();
}

void TableModel::removeItem(int index)
{
    if (index < 0 || index >= m_data.size()) {
        qWarning() << "[TableModel] Неверный индекс для удаления:" << index;
        return;
    }

    qDebug() << "[TableModel] Удаляем строку:" << index;

    beginRemoveRows(QModelIndex(), index, index);
    m_data.removeAt(index);
    endRemoveRows();

    emit countChanged();
}

void TableModel::clear()
{
    if (m_data.isEmpty()) {
        qDebug() << "[TableModel] Модель уже пуста";
        return;
    }

    qDebug() << "[TableModel] Очищаем все данные";

    beginResetModel();
    m_data.clear();
    endResetModel();

    emit countChanged();
}

QVariant TableModel::get(int row, const QString &roleName) const
{
    if (row < 0 || row >= m_data.size()) {
        return QVariant();
    }

    const RowData &rowData = m_data.at(row);

    if (roleName == "name" || roleName == "nameRole") {
        return rowData.name;
    } else if (roleName == "value" || roleName == "valueRole") {
        return rowData.value;
    } else if (roleName == "display") {
        // Для первой колонки
        return rowData.name;
    }

    qWarning() << "[TableModel] Неизвестная роль:" << roleName;
    return QVariant();
}

void TableModel::debugInfo() const
{
    qDebug() << "=== TableModel Debug Info ===";
    qDebug() << "Всего строк:" << rowCount();
    qDebug() << "Колонок:" << columnCount();
    qDebug() << "Данные в памяти:" << m_data.size();

    for (int i = 0; i < m_data.size(); ++i) {
        qDebug() << "  Строка" << i << ":"
                 << "name =" << m_data[i].name
                 << "value =" << m_data[i].value;
    }
    qDebug() << "=== Конец отладки ===";
}
