// src/core/viewmodels/tablemodelviolations.cpp
#include "tablemodelviolations.h"
#include "logging.h"

TableModelViolations::TableModelViolations(TableModelIntervals *intervals, UnifiedInfoStorage *storage, QObject *parent)
    : QAbstractTableModel(parent)
    , m_intervals(intervals)
    , m_storage(storage)
{
    m_visualData = toVisualData(m_data);
    fillFromModel();

    Logger::logInfo(QString("[TableModelViolations] Создан, строк: %1").arg(m_data.size()));
}

TableViolations::RowVisualData TableModelViolations::createHeader() const {
    TableViolations::RowVisualData header;
    header.minutesStreak = "Зачтено, минут";
    header.minutesTotal = "Всего, минут";
    return header;
}

QVariant TableModelViolations::headerData(int column, int role) const
{
    if (role == Qt::DisplayRole) {
        switch(column) {
        case 0: return "Зачтено, минут";
        case 1: return "Всего, минут";
        default: return QVariant();
        }
    }
    return QVariant();
}

int TableModelViolations::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;

    return m_data.size();
}

int TableModelViolations::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return 2;
}

QVariant TableModelViolations::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() ||
        index.row() < 0 || index.row() >= m_data.size() ||
        index.column() < 0 || index.column() >= columnCount()) {
        return QVariant();
    }

    if (index.row() == 0) {
        if (role == Qt::DisplayRole) {
            switch(index.column()) {
            case 0: return "Зачтено, минут";
            case 1: return "Всего, минут";
            }
        }
        return QVariant();
    }

    const TableViolations::ViolationCounters row = m_data.at(index.row());

    if (role == Qt::DisplayRole) {
        switch(index.column()) {
        case 0:
            if(row.violationMinutes != 404) return row.violationMinutes;
            else return QVariant(" ");
        case 1:
            if(row.totalMinutes != 404) return row.totalMinutes;
            else return QVariant(" ");
        default:
            return QVariant();
        }
    }

    return QVariant();
}

QHash<int, QByteArray> TableModelViolations::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[Qt::DisplayRole] = "display";
    roles[TimeStreakRole] = "streak";
    roles[TimeTotalRole] = "total";
    return roles;
}

void TableModelViolations::addItem(const int index, const int timeStreak, const int timeTotal)
{
    beginInsertRows(QModelIndex(), m_data.size(), m_data.size());

    TableViolations::ViolationCounters rowData;
    rowData.violationMinutes = timeStreak;
    rowData.totalMinutes = timeTotal;

    // Сохраняем индекс в violationMinutes для совместимости
    m_data.append(rowData);

    m_visualData = toVisualData(m_data);

    endInsertRows();

    emit countChanged();
}

void TableModelViolations::removeItem(int index)
{
    if (index <= 0 || index >= m_data.size()) {
        Logger::logWarning(QString("[TableModelViolations] Неверный индекс для удаления: %1").arg(index));
        return;
    }

    Logger::logInfo(QString("[TableModelViolations] Удаляем строку: %1").arg(index));

    beginRemoveRows(QModelIndex(), index, index);
    m_data.removeAt(index);
    m_visualData = toVisualData(m_data);
    endRemoveRows();

    emit countChanged();
}

void TableModelViolations::clear()
{
    if (m_data.isEmpty()) {
        Logger::logInfo("[TableModelViolations] Модель уже пуста");
        return;
    }

    Logger::logInfo("[TableModelViolations] Очищаем все данные");

    beginResetModel();
    m_data.clear();
    endResetModel();

    emit countChanged();
}

QVariant TableModelViolations::get(int row, const QString &roleName) const
{
    if (row < 0 || row >= m_data.size()) {
        return QVariant();
    }

    const TableViolations::ViolationCounters &rowDisplay = m_data.at(row);

    if (roleName == "streak") {
        return rowDisplay.violationMinutes;
    } else if(roleName == "total") {
        return rowDisplay.totalMinutes;
    }

    Logger::logWarning(QString("[TableModelViolations] Неизвестная роль: %1").arg(roleName));
    return QVariant();
}

void TableModelViolations::debugInfo() const
{
    Logger::logInfo(" == = TableModelViolations Debug Info ==  ");
    Logger::logInfo(QString("Всего строк: %1").arg(rowCount()));
    Logger::logInfo(QString("Колонок: %1").arg(columnCount()));
    Logger::logInfo(QString("Данные в памяти: %1").arg(m_data.size()));

    for (int i = 0; i < m_data.size(); ++i) {
        Logger::logInfo(QString("  Строка %1: streak = %2, total = %3")
                            .arg(i)
                            .arg(m_data[i].violationMinutes)
                            .arg(m_data[i].totalMinutes));
    }
    Logger::logInfo(" == = Конец отладки ==  ");
}

bool TableModelViolations::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid()) {
        Logger::logWarning("[TableModelViolations] setData: невалидный индекс");
        return false;
    }

    if (index.row() < 0 || index.row() >= m_data.size()) {
        Logger::logWarning(QString("[TableModelViolations] setData: строка %1 вне диапазона").arg(index.row()));
        return false;
    }

    if (index.column() < 0 || index.column() >= columnCount()) {
        Logger::logWarning(QString("[TableModelViolations] setData: колонка %1 вне диапазона").arg(index.column()));
        return false;
    }

    if (role == Qt::EditRole) {
        TableViolations::ViolationCounters &row = m_data[index.row()];
        bool dataChanged_flag = false;

        switch(index.column()) {
        case 0: {
            int streak = value.toInt();
            if(row.violationMinutes != streak) {
                row.violationMinutes = streak;
                dataChanged_flag = true;
            }
            break;
        }

        case 1: {
            int total = value.toInt();
            if(row.totalMinutes != total) {
                row.totalMinutes = total;
                dataChanged_flag = true;
            }
            break;
        }

        default:
            Logger::logWarning(QString("[TableModelViolations] setData: неизвестная колонка: %1").arg(index.column()));
            return false;
        }

        if (dataChanged_flag) {
            if (index.row() < m_visualData.size()) {
                TableViolations::RowVisualData &visualRow = m_visualData[index.row()];
                visualRow.minutesStreak = QString::number(row.violationMinutes);
                visualRow.minutesTotal = QString::number(row.totalMinutes);
            }

            emit dataChanged(index, index, {Qt::EditRole, Qt::DisplayRole});

            Logger::logInfo(QString("[TableModelViolations] setData: данные обновлены, строка %1, колонка %2, новое значение: %3")
                                .arg(index.row())
                                .arg(index.column())
                                .arg(value.toString()));

            return true;
        }

        Logger::logInfo("[TableModelViolations] setData: данные не изменились");
        return true;
    }

    Logger::logWarning(QString("[TableModelViolations] setData: неподдерживаемая роль: %1").arg(role));
    return false;
}

Qt::ItemFlags TableModelViolations::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;

    if (index.row() == 0)
        return Qt::ItemIsEnabled;

    const TableViolations::ViolationCounters &row = m_data.at(index.row());

    if (row.violationMinutes == 404 && row.totalMinutes == 404) {
        return Qt::ItemIsEnabled;
    }

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

QVector<TableViolations::RowVisualData> TableModelViolations::toVisualData(const QVector<TableViolations::ViolationCounters>& data) {
    QVector<TableViolations::RowVisualData> visualData;

    TableViolations::RowVisualData header;
    header.minutesStreak = "Зачтено, минут";
    header.minutesTotal = "Всего, минут";
    visualData.append(header);

    for(int i = 1; i < data.size(); i++) {
        TableViolations::RowVisualData newRow;
        newRow.minutesStreak = data.at(i).violationMinutes != 404 ? QString::number(data.at(i).violationMinutes) : " ";
        newRow.minutesTotal = data.at(i).totalMinutes != 404 ? QString::number(data.at(i).totalMinutes) : " ";
        visualData.append(newRow);
    }
    return visualData;
}

void TableModelViolations::fillFromModel()
{
    if(!m_intervals) {
        Logger::logError("No interval table pointer found!");
        return;
    }
    beginResetModel();

    m_data.clear();

    // Добавляем заголовок
    TableViolations::ViolationCounters headerData;
    headerData.violationMinutes = 404;
    headerData.totalMinutes = 404;
    m_data.append(headerData);

    m_data.reserve(m_intervals->rowCount());
    for (int i = 1; i < m_intervals->rowCount(); i++) {
        TableViolations::ViolationCounters item;

        QVariant indexVariant = m_intervals->get(i, "index");
        int idx = indexVariant.toInt();

        Logger::logInfo("FillFromModel: receiving index from model: " + QString::number(idx));

        if(idx == 404) {
            // Это строка-разделитель (только температура)
            item.violationMinutes = 404;
            item.totalMinutes = 404;
        } else {
            // Обычная строка с данными
            item.violationMinutes = 0;
            item.totalMinutes = 0;
        }
        m_data.append(item);
    }

    m_visualData = toVisualData(m_data);

    endResetModel();
}