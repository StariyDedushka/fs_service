// src/core/viewmodels/tablemodel.cpp
#include "tablemodelviolations.h"
#include <QDebug>

TableModelViolations::TableModelViolations(QObject *parent)
    : QAbstractTableModel(parent)
{
    createHeader();
    for(int i  =  0; i < 10; i +  + ) {
        RowData data;
        data.counted  =  QString::number(i * 5);
        data.total  =  QString::number(i * 6 % 20);
        m_data.append(data);
    }

    qDebug() << "[TableModelViolations] Создан, строк:" << m_data.size();
}

void TableModelViolations::createHeader() {
    RowData header;
    header.counted  =  "Зачтено";
    header.total  =  "Всего";
    m_data.append(header);
}

int TableModelViolations::rowCount(const QModelIndex &parent) const
{
    // Для табличных моделей возвращаем 0, если parent валидный
    if (parent.isValid())
        return 0;

    return m_data.size();
}

int TableModelViolations::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return 2; // все колонки
}

QVariant TableModelViolations::data(const QModelIndex &index, int role) const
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
            return row.counted;
        else if(index.column()  ==  1)
            return row.total;
    } else if (role  ==  CountedRole) {
        return row.counted;
    } else if (role  ==  TotalRole) {
        return row.total;
    }

    return QVariant();
}

QHash<int, QByteArray> TableModelViolations::roleNames() const
{
    // Определяем имена ролей для QML
    QHash<int, QByteArray> roles;
    roles[Qt::DisplayRole]  =  "display";
    roles[CountedRole]  =  "counted";
    roles[TotalRole]  =  "total";
    return roles;
}

void TableModelViolations::addItem(const QString &counted, const QString &total)
{
    // qDebug() << "[TableModelViolations] Добавляем:" << name << " = " << value;

    // Начинаем вставку строки
    beginInsertRows(QModelIndex(), m_data.size(), m_data.size());

    RowData newRow;
    newRow.counted  =  counted;
    newRow.total  =  total;
    m_data.append(newRow);

    endInsertRows();

    // Сигнализируем об изменении количества
    emit countChanged();
}

void TableModelViolations::removeItem(int index)
{
    if (index < 0 || index >=  m_data.size()) {
        qWarning() << "[TableModelViolations] Неверный индекс для удаления:" << index;
        return;
    }

    qDebug() << "[TableModelViolations] Удаляем строку:" << index;

    beginRemoveRows(QModelIndex(), index, index);
    m_data.removeAt(index);
    endRemoveRows();

    emit countChanged();
}

void TableModelViolations::clear()
{
    if (m_data.isEmpty()) {
        qDebug() << "[TableModelViolations] Модель уже пуста";
        return;
    }

    qDebug() << "[TableModelViolations] Очищаем все данные";

    beginResetModel();
    m_data.clear();
    endResetModel();

    emit countChanged();
}

QVariant TableModelViolations::get(int row, const QString &roleName) const
{
    if (row < 0 || row >=  m_data.size()) {
        return QVariant();
    }

    const RowData &rowData  =  m_data.at(row);

    if (roleName  ==  "counted" || roleName  ==  "countedRole") {
        return rowData.counted;
    } else if (roleName  ==  "total" || roleName  ==  "totalRole") {
        return rowData.total;
    } else if (roleName  ==  "display") {
        // Для первой колонки
        return rowData.counted;
    }

    qWarning() << "[TableModelViolations] Неизвестная роль:" << roleName;
    return QVariant();
}

void TableModelViolations::debugInfo() const
{
    qDebug() << " ==  =  TableModelViolations Debug Info  ==  = ";
    qDebug() << "Всего строк:" << rowCount();
    qDebug() << "Колонок:" << columnCount();
    qDebug() << "Данные в памяти:" << m_data.size();

    for (int i  =  0; i < m_data.size();  +  + i) {
        qDebug() << "  Строка" << i << ":"
                 << "counted  = " << m_data[i].counted
                 << "total  = " << m_data[i].total;
    }
    qDebug() << " ==  =  Конец отладки  ==  = ";
}
