// src/core/viewmodels/tablemodel.cpp
#include "tablemodelintervals.h"
#include "logging.h"

TableModelIntervals::TableModelIntervals(UnifiedInfoStorage *storage, QObject *parent)
    : QAbstractTableModel(parent)
    , m_storage(storage)
{
    TableIntervals::RangeTableEntry headerData;
    headerData.index = 0;
    headerData.temperature = 0;
    headerData.allowedDuration = 0;
    headerData.isCumulative = false;
    headerData.displayTemperatureOnly = false;
    headerData.isNorm = false;
    m_data.append(headerData);

    m_visualData = toVisualData(m_data);

    fillWithPresetValues(0);

    Logger::logInfo(QString("[TableModelIntervals] Создан, строк: %1").arg(m_data.size()));
}

TableIntervals::RowVisualData TableModelIntervals::createHeader() const {
    TableIntervals::RowVisualData header;
    header.index = "Интервал, №";
    header.temperature = "Температура, °С";
    header.allowedDuration = "Допуск, мин.";
    header.isCumulative = "Тип допуска";
    return header;
}

QVariant TableModelIntervals::headerData(int column, int role) const
{
    if (role == Qt::DisplayRole) {
        switch(column) {
        case 0: return "Интервал, №";
        case 1: return "Температура, °С";
        case 2: return "Допуск, мин.";
        case 3: return "Тип допуска";
        default: return QVariant();
        }
    }
    return QVariant();
}

int TableModelIntervals::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;

    return m_data.size();
}

int TableModelIntervals::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return 4;
}

QVariant TableModelIntervals::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() ||
        index.row() < 0 || index.row() >= m_data.size() ||
        index.column() < 0 || index.column() >= columnCount()) {
        return QVariant();
    }

    if (index.row() == 0) {
        if (role == Qt::DisplayRole) {
            switch(index.column()) {
            case 0: return "Интервал, №";
            case 1: return "Температура, °С";
            case 2: return "Допуск, мин.";
            case 3: return "Тип допуска";
            }
        }
        return QVariant();
    }

    const TableIntervals::RangeTableEntry row = m_data.at(index.row());

    if (role == Qt::DisplayRole) {
        switch(index.column()) {
        case 0:
            if(row.index != 404) return row.index;
            else return QVariant("");
        case 1:
            if(row.temperature != 404) return row.temperature;
            else return QVariant("");
        case 2:
            if(!row.displayTemperatureOnly && row.allowedDuration != 404) return row.allowedDuration;
            else return QVariant("");
        case 3:
            if(row.isNorm) return "Норма";
            else if(!row.displayTemperatureOnly) {
                return row.isCumulative ? "Суммарно" : "Однократно";
            }
            else return QVariant("");
        default:
            return QVariant();
        }
    }

    return QVariant();
}

QHash<int, QByteArray> TableModelIntervals::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[Qt::DisplayRole] = "display";
    roles[IntervalRole] = "index";
    roles[TemperatureRole] = "temperature";
    roles[ErrorRole] = "allowedDuration";
    roles[ErrorTypeRole] = "isCumulative";
    roles[NormRole] = "norm";
    return roles;
}

void TableModelIntervals::addItem(const int index, const double temperature,
                                  const int allowedDuration, const bool isCumulative,
                                  const bool isNorm)
{
    beginInsertRows(QModelIndex(), m_data.size(), m_data.size());

    TableIntervals::RangeTableEntry rowData;
    rowData.index = index;
    rowData.temperature = temperature;
    rowData.allowedDuration = allowedDuration;
    rowData.isCumulative = isCumulative;
    rowData.isNorm = isNorm;
    rowData.displayTemperatureOnly = (index == 404);
    m_data.append(rowData);

    m_visualData = toVisualData(m_data);

    endInsertRows();

    emit countChanged();
}

void TableModelIntervals::removeItem(int index)
{
    if (index <= 0 || index >= m_data.size()) {
        Logger::logWarning(QString("[TableModelIntervals] Неверный индекс для удаления: %1").arg(index));
        return;
    }

    Logger::logInfo(QString("[TableModelIntervals] Удаляем строку: %1").arg(index));

    beginRemoveRows(QModelIndex(), index, index);
    m_data.removeAt(index);
    m_visualData = toVisualData(m_data);
    endRemoveRows();
}

void TableModelIntervals::clear()
{
    if (m_data.isEmpty()) {
        Logger::logInfo("[TableModelIntervals] Модель уже пуста");
        return;
    }

    Logger::logInfo("[TableModelIntervals] Очищаем все данные");

    beginResetModel();
    m_data.clear();
    endResetModel();
}

QVariant TableModelIntervals::get(int row, const QString &roleName) const
{
    if (row < 0 || row >= m_data.size()) {
        return QVariant();
    }

    TableIntervals::RangeTableEntry rowDisplay = m_data.at(row);

    if (roleName == "index" || roleName == "intervalRole") {
        return rowDisplay.index;
    } else if (roleName == "temperature") {
        return QString::number(rowDisplay.temperature);
    } else if(roleName == "allowedDuration" || roleName == "errorRole") {
        return rowDisplay.allowedDuration;
    } else if(roleName == "isCumulative" || roleName == "errorTypeRole") {
        return rowDisplay.isCumulative;
    } else if (roleName == "display") {
        return rowDisplay.index;
    } else if (roleName == "norm") {
        auto it = std::find_if(m_data.begin(), m_data.end(),
                               [](const TableIntervals::RangeTableEntry& row) {
                                   return row.isNorm == true;
                               });
        if(it != m_data.end()) {
            int index = std::distance(m_data.begin(), it);
            return index;
        }
        return 0;
    }

    Logger::logWarning(QString("[TableModelIntervals] Неизвестная роль: %1").arg(roleName));
    return QVariant();
}

void TableModelIntervals::debugInfo() const
{
    Logger::logInfo(" == = TableModelIntervals Debug Info ==  ");
    Logger::logInfo(QString("Всего строк: %1").arg(rowCount()));
    Logger::logInfo(QString("Колонок: %1").arg(columnCount()));
    Logger::logInfo(QString("Данные в памяти: %1").arg(m_data.size()));

    for (int i = 0; i < m_data.size(); ++i) {
        Logger::logInfo(QString("  Строка %1: index = %2, temperature = %3")
                            .arg(i)
                            .arg(m_data[i].index)
                            .arg(m_data[i].temperature));
    }
    Logger::logInfo(" == = Конец отладки ==  ");
}

bool TableModelIntervals::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid()) {
        Logger::logWarning("[TableModelIntervals] setData: невалидный индекс");
        return false;
    }

    if (index.row() < 0 || index.row() >= m_data.size()) {
        Logger::logWarning(QString("[TableModelIntervals] setData: строка %1 вне диапазона").arg(index.row()));
        return false;
    }

    if (index.column() < 0 || index.column() >= columnCount()) {
        Logger::logWarning(QString("[TableModelIntervals] setData: колонка %1 вне диапазона").arg(index.column()));
        return false;
    }

    if (role == Qt::EditRole) {
        TableIntervals::RangeTableEntry &row = m_data[index.row()];
        bool dataChanged_flag = false;

        switch(index.column()) {
        case 0: {
            Logger::logWarning("Can't edit the index field");
            break;
        }

        case 1: {
            double temperature = value.toDouble();
            if(row.temperature != temperature) {
                row.temperature = temperature;
                dataChanged_flag = true;
            }
            break;
        }

        case 2: {
            bool ok;
            int newTime = value.toInt(&ok);
            if (!ok || newTime < 0) {
                Logger::logWarning(QString("[TableModelIntervals] setData: неверное время: %1").arg(value.toString()));
                return false;
            }

            if (row.allowedDuration != newTime) {
                row.allowedDuration = newTime;
                dataChanged_flag = true;
            }
            break;
        }

        case 3: {
            QString typeStr = value.toString().trimmed().toLower();
            bool newCumulative;

            if (typeStr == "суммарно" || typeStr == "sum") {
                newCumulative = true;
            } else if (typeStr == "однократно" || typeStr == "single") {
                newCumulative = false;
            } else {
                Logger::logWarning(QString("[TableModelIntervals] setData: неверный тип допуска: %1").arg(typeStr));
                return false;
            }

            if (row.isCumulative != newCumulative) {
                row.isCumulative = newCumulative;
                dataChanged_flag = true;
            }
            break;
        }

        default:
            Logger::logWarning(QString("[TableModelIntervals] setData: неизвестная колонка: %1").arg(index.column()));
            return false;
        }

        if (dataChanged_flag) {
            if (index.row() < m_visualData.size()) {
                TableIntervals::RowVisualData &visualRow = m_visualData[index.row()];
                visualRow.index = row.index != 404 ? QString::number(row.index) : " ";
                visualRow.temperature = row.temperature != 404 ? QString::number(row.temperature) : " ";
                if(!row.displayTemperatureOnly) {
                    visualRow.allowedDuration = row.allowedDuration != 404 ? QString::number(row.allowedDuration) : " ";
                    visualRow.isCumulative = row.isCumulative ? "Суммарно" : "Однократно";
                }
            }

            emit dataChanged(index, index, {Qt::EditRole, Qt::DisplayRole});

            Logger::logInfo(QString("[TableModelIntervals] setData: данные обновлены, строка %1, колонка %2, новое значение: %3")
                                .arg(index.row())
                                .arg(index.column())
                                .arg(value.toString()));

            return true;
        }

        Logger::logInfo("[TableModelIntervals] setData: данные не изменились");
        return true;
    }

    Logger::logWarning(QString("[TableModelIntervals] setData: неподдерживаемая роль: %1").arg(role));
    return false;
}

Qt::ItemFlags TableModelIntervals::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;

    if (index.row() == 0)
        return Qt::ItemIsEnabled;

    const TableIntervals::RangeTableEntry &row = m_data.at(index.row());

    if (row.index == 404 && row.allowedDuration == 404) {
        return index.column() == 1 ? Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable
                                   : Qt::ItemIsEnabled;
    }

    if (row.temperature == 404) {
        if (index.column() == 0 || index.column() == 1)
            return Qt::ItemIsEnabled;
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
    }

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

QVector<TableIntervals::RowVisualData> TableModelIntervals::toVisualData(const QVector<TableIntervals::RangeTableEntry>& data) {
    QVector<TableIntervals::RowVisualData> visualData;

    TableIntervals::RowVisualData header;
    header.index = "Интервал, №";
    header.temperature = "Температура, °С";
    header.allowedDuration = "Допуск, мин.";
    header.isCumulative = "Тип допуска";
    visualData.append(header);

    for(int i = 1; i < data.size(); i++) {
        TableIntervals::RowVisualData newRow;
        newRow.index = data.at(i).index != 404 && !data.at(i).displayTemperatureOnly ? QString::number(data.at(i).index) : " ";
        newRow.temperature = data.at(i).temperature != 404 ? QString::number(data.at(i).temperature) : " ";
        if(!data.at(i).displayTemperatureOnly) {
            newRow.allowedDuration = data.at(i).allowedDuration != 404 ? QString::number(data.at(i).allowedDuration) : " ";
            newRow.isCumulative = data.at(i).isCumulative ? "Суммарно" : "Однократно";
        }
        visualData.append(newRow);
    }
    return visualData;
}

void TableModelIntervals::fillWithPresetValues(int range) {
    if (range < 0 || range >= TablePresets::m_allPresets.size()) {
        return;
    }

    m_currentPreset = range;
    Logger::logInfo(QString("Current Preset index changed: %1").arg(range));
    beginResetModel();

    m_data.clear();

    TableIntervals::RangeTableEntry headerData;
    headerData.index = 404;
    headerData.temperature = 404;
    headerData.allowedDuration = 404;
    headerData.isCumulative = false;
    headerData.displayTemperatureOnly = false;
    headerData.isNorm = false;
    m_data.append(headerData);

    m_data.reserve(TablePresets::m_allPresets[range].size() + 1);
    for (const auto& item : TablePresets::m_allPresets[range]) {
        m_data.append(item);
    }
    m_storage->setPreset(m_data);
    m_storage->setPresetIndex(range);

    m_visualData = toVisualData(m_data);

    endResetModel();
}

void TableModelIntervals::fillFromDeviceData(const QVector<TableIntervals::RangeTableEntry>& data) {
    beginResetModel();
    m_data.clear();

    // Добавляем заголовок как первую строку
    TableIntervals::RangeTableEntry headerData;
    headerData.index = 404;
    headerData.temperature = 404;
    headerData.allowedDuration = 404;
    headerData.isCumulative = false;
    headerData.displayTemperatureOnly = false;
    headerData.isNorm = false;
    m_data.append(headerData);

    // Добавляем данные из устройства
    for (const auto& item : data) {
        m_data.append(item);
    }

    m_visualData = toVisualData(m_data);
    endResetModel();
}