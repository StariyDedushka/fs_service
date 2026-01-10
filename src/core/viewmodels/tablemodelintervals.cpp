// src/core/viewmodels/tablemodel.cpp
#include "tablemodelintervals.h"
#include <QDebug>

TableModelIntervals::TableModelIntervals(QObject *parent)
    : QAbstractTableModel(parent)
{

    createHeader();
    for(int i  =  0; i < 10; i +  + ) {
        RowData data;
        data.interval  =  QString::number(i * 5);
        data.temperature  =  QString::number(i * 6 % 20);
        data.error  =  QString::number(i * 10 % 12);
        data.errorType  =  "test";
        m_data.append(data);
    }

    qDebug() << "[TableModelIntervals] Создан, строк:" << m_data.size();
}

void TableModelIntervals::createHeader() {
    RowData header;
    header.interval  =  "Интервал, сек.";
    header.temperature  =  "Температура, °С";
    header.error  =  "Допуск, мин.";
    header.errorType  =  "Тип допуска";
    m_data.append(header);
}

int TableModelIntervals::rowCount(const QModelIndex &parent) const
{
    // Для табличных моделей возвращаем 0, если parent валидный
    if (parent.isValid())
        return 0;

    return m_data.size();
}

int TableModelIntervals::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return 4; // все колонки
}

QVariant TableModelIntervals::data(const QModelIndex &index, int role) const
{
    // Проверяем валидность индекса
    if (!index.isValid() ||
        index.row() < 0 || index.row() >=  m_data.size() ||
        index.column() < 0 || index.column() >=  rowCount()) {
        return QVariant();
    }

    const RowData &row  =  m_data.at(index.row());

    // Обрабатываем разные роли
    if (role  ==  Qt::DisplayRole) {
        // Для TableView: возвращаем данные для конкретной колонки
        if(index.column()  ==  0)
            return row.interval;
        else if(index.column()  ==  1)
            return row.temperature;
        else if(index.column()  ==  2)
            return row.error;
        else if(index.column()  ==  3)
            return row.errorType;
    } else if (role  ==  IntervalRole) {
        return row.interval;
    } else if (role  ==  TemperatureRole) {
        return row.temperature;
    } else if(role  ==  ErrorRole) {
        return row.error;
    } else if(role  ==  ErrorTypeRole) {
        return row.errorType;
    }

    return QVariant();
}

QHash<int, QByteArray> TableModelIntervals::roleNames() const
{
    // Определяем имена ролей для QML
    QHash<int, QByteArray> roles;
    roles[Qt::DisplayRole]  =  "display";
    roles[IntervalRole]  =  "interval";
    roles[TemperatureRole]  =  "temperature";
    roles[ErrorRole]  =  "error";
    roles[ErrorTypeRole]  =  "errorType";
    return roles;
}

void TableModelIntervals::addItem(const QString &interval, const QString &temperature,
                        const QString &error, const QString &errorType)
{
    // qDebug() << "[TableModelIntervals] Добавляем:" << name << " = " << value;

    // Начинаем вставку строки
    beginInsertRows(QModelIndex(), m_data.size(), m_data.size());

    RowData newRow;
    newRow.interval  =  interval;
    newRow.temperature  =  temperature;
    newRow.error  =  error;
    newRow.errorType  =  errorType;
    m_data.append(newRow);

    endInsertRows();

    // Сигнализируем об изменении количества
    emit countChanged();
}

void TableModelIntervals::removeItem(int index)
{
    if (index < 0 || index >=  m_data.size()) {
        qWarning() << "[TableModelIntervals] Неверный индекс для удаления:" << index;
        return;
    }

    qDebug() << "[TableModelIntervals] Удаляем строку:" << index;

    beginRemoveRows(QModelIndex(), index, index);
    m_data.removeAt(index);
    endRemoveRows();

    emit countChanged();
}

void TableModelIntervals::clear()
{
    if (m_data.isEmpty()) {
        qDebug() << "[TableModelIntervals] Модель уже пуста";
        return;
    }

    qDebug() << "[TableModelIntervals] Очищаем все данные";

    beginResetModel();
    m_data.clear();
    endResetModel();

    emit countChanged();
}

QVariant TableModelIntervals::get(int row, const QString &roleName) const
{
    if (row < 0 || row >=  m_data.size()) {
        return QVariant();
    }

    const RowData &rowData  =  m_data.at(row);

    if (roleName  ==  "interval" || roleName  ==  "intervalRole") {
        return rowData.interval;
    } else if (roleName  ==  "temperature" || roleName  ==  "temperatureRole") {
        return rowData.temperature;
    } else if(roleName  ==  "error" || roleName  ==  "errorRole") {
        return rowData.error;
    } else if(roleName  ==  "errorType" || roleName  ==  "errorTypeRole" ) {
        return rowData.errorType;
    } else if (roleName  ==  "display") {
        // Для первой колонки
        return rowData.interval;
    }

    qWarning() << "[TableModelIntervals] Неизвестная роль:" << roleName;
    return QVariant();
}

void TableModelIntervals::debugInfo() const
{
    qDebug() << " ==  =  TableModelIntervals Debug Info  ==  = ";
    qDebug() << "Всего строк:" << rowCount();
    qDebug() << "Колонок:" << columnCount();
    qDebug() << "Данные в памяти:" << m_data.size();

    for (int i  =  0; i < m_data.size();  +  + i) {
        qDebug() << "  Строка" << i << ":"
                 << "interval  = " << m_data[i].interval
                 << "temperature  = " << m_data[i].temperature;
    }
    qDebug() << " ==  =  Конец отладки  ==  = ";
}
