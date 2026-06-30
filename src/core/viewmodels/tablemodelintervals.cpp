// src/core/viewmodels/tablemodel.cpp
#include "tablemodelintervals.h"
#include <QDebug>

TableModelIntervals::TableModelIntervals(UnifiedInfoStorage *storage, QObject *parent)
    : QAbstractTableModel(parent)
    , m_storage(storage)
{
    createHeader();
    fillWithPresetValues(1);

    qDebug() << "[TableModelIntervals] Создан, строк:" << m_data.size();
}

void TableModelIntervals::createHeader() {
    Data::RowVisualData header;
    header.index = "Интервал, №";
    header.range = "Температура, °С";
    header.acceptableTime = "Допуск, мин.";
    header.ratingType = "Тип допуска";
    m_visualData.append(header);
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
        index.row() < 0 || index.row() >= m_data.size() ||
        index.column() < 0 || index.column() >= columnCount()) {
        return QVariant();
    }

    const Data::RowData row = m_data.at(index.row());

    // Обрабатываем разные роли
    if (role == Qt::DisplayRole) {
        // Для TableView: возвращаем данные для конкретной колонки
        switch(index.column()) {
        case 0:
            return row.index;
        case 1:
            return QString("От %1 до %2").arg(row.min).arg(row.max);
        case 2:
            return row.acceptableTime;
        case 3:
            return row.ratingType;
        default:
            return QVariant();
        }
    } else if (role == IntervalRole) {
        return row.index;
    } else if (role == RangeRole) {
        return QString("От %1 до %2").arg(row.min).arg(row.max);
    } else if (role == ErrorRole) {
        return row.acceptableTime;
    } else if (role == ErrorTypeRole) {
        return row.ratingType;
    }

    return QVariant();
}

QHash<int, QByteArray> TableModelIntervals::roleNames() const
{
    // Определяем имена ролей для QML
    QHash<int, QByteArray> roles;
    roles[Qt::DisplayRole] = "display";
    roles[IntervalRole] = "index";
    roles[RangeRole] = "range";
    roles[ErrorRole] = "acceptableTime";
    roles[ErrorTypeRole] = "ratingType";
    return roles;
}

void TableModelIntervals::addItem(const int index, const int min, const int max,
                        const int acceptableTime, const Data::RatingType ratingType)
{
    // qDebug() << "[TableModelIntervals] Добавляем:" << name << " = " << value;

    // Начинаем вставку строки
    beginInsertRows(QModelIndex(), m_data.size(), m_data.size());

    Data::RowData rowData;
    rowData.index = index;
    rowData.min = min;
    rowData.max = max;
    rowData.acceptableTime = acceptableTime;
    rowData.ratingType = ratingType;
    m_data.append(rowData);

    m_visualData = toVisualData(m_data);
    beginInsertRows(QModelIndex(), m_visualData.size(), m_visualData.size());
    endInsertRows();

    Data::RowVisualData newRow;
    newRow.index = QString::number(index);
    newRow.range = QString::number(min) + " — " + QString::number(max);
    newRow.acceptableTime = QString::number(acceptableTime);
        switch(ratingType) {
        case Data::RatingType::Sum:
            newRow.ratingType = "Суммарно";
            break;
        case Data::RatingType::Single:
            newRow.ratingType = "Единоразово";
            break;
        case Data::RatingType::None:
            newRow.ratingType = "Нет";
            break;

    }

    m_visualData.append(newRow);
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
    if (row < 0 || row >= m_data.size()) {
        return QVariant();
    }

    Data::RowData rowDisplay = m_data.at(row);

    if (roleName == "index" || roleName == "intervalRole") {
        return rowDisplay.index;
    } else if (roleName == "range") {
        return QString("От %1 до %2").arg(rowDisplay.min).arg(rowDisplay.max);
    } else if(roleName == "acceptableTime" || roleName == "errorRole") {
        return rowDisplay.acceptableTime;
    } else if(roleName == "ratingType" || roleName == "errorTypeRole") {
        return rowDisplay.ratingType;
    } else if (roleName == "display") {
        return rowDisplay.index;
    }

    qWarning() << "[TableModelIntervals] Неизвестная роль:" << roleName;
    return QVariant();
}

void TableModelIntervals::debugInfo() const
{
    qDebug() << " == = TableModelIntervals Debug Info ==  ";
    qDebug() << "Всего строк:" << rowCount();
    qDebug() << "Колонок:" << columnCount();
    qDebug() << "Данные в памяти:" << m_data.size();

    for (int i = 0; i < m_data.size(); ++i) {
        qDebug() << "  Строка" << i << ":"
                 << "index  = " << m_data[i].index
                 << "range  = " << m_data[i].min << m_data[i].max;
    }
    qDebug() << " == = Конец отладки ==  ";
}


bool TableModelIntervals::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid()) {
        qWarning() << "[TableModelIntervals] setData: невалидный индекс";
        return false;
    }

    if (index.row() < 0 || index.row() >= m_data.size()) {
        qWarning() << "[TableModelIntervals] setData: строка" << index.row() << "вне диапазона";
        return false;
    }

    if (index.column() < 0 || index.column() >= columnCount()) {
        qWarning() << "[TableModelIntervals] setData: колонка" << index.column() << "вне диапазона";
        return false;
    }

    // 2. Проверяем роль - TableView использует Qt::EditRole при редактировании
    if (role == Qt::EditRole) {
        // Получаем ссылку на данные строки
        Data::RowData &row = m_data[index.row()];
        bool dataChanged_flag = false;

        // 3. Обрабатываем каждую колонку отдельно
        switch(index.column()) {
        case 0: { // Индекс интервала
            Logger::logWarning("Can't edit the index field");
        }

        case 1: { // Диапазон температур
            QString rangeStr = value.toString().trimmed();

            // Убираем "От " в начале, если есть
            if (rangeStr.startsWith("От ", Qt::CaseInsensitive)) {
                rangeStr = rangeStr.mid(3).trimmed();
            }

            // Разбиваем по " до "
            QStringList parts = rangeStr.split(" до ", Qt::SkipEmptyParts);

            double minVal = 0.0, maxVal = 0.0;
            bool validRange = false;

            if (parts.size() == 2) {
                bool ok1, ok2;
                minVal = parts[0].trimmed().toDouble(&ok1);
                maxVal = parts[1].trimmed().toDouble(&ok2);
                validRange = ok1 && ok2;
            } else if (parts.size() == 1) {
                // Пользователь мог ввести одно число
                bool ok;
                double singleVal = parts[0].trimmed().toDouble(&ok);
                if (ok) {
                    minVal = singleVal;
                    maxVal = singleVal;
                    validRange = true;
                }
            }

            if (!validRange) {
                qWarning() << "[TableModelIntervals] setData: неверный формат диапазона:" << value.toString();
                return false;
            }

            if (row.min != minVal || row.max != maxVal) {
                row.min = minVal;
                row.max = maxVal;
                dataChanged_flag = true;
            }
            break;
        }

        case 2: { // Допустимое время
            bool ok;
            int newTime = value.toInt(&ok);
            if (!ok || newTime < 0) {
                qWarning() << "[TableModelIntervals] setData: неверное время:" << value;
                return false;
            }

            if (row.acceptableTime != newTime) {
                row.acceptableTime = newTime;
                dataChanged_flag = true;
            }
            break;
        }

        case 3: { // Тип допуска
            QString ratingStr = value.toString().trimmed().toLower();
            Data::RatingType newType;

            if (ratingStr == "суммарно" || ratingStr == "sum") {
                newType = Data::RatingType::Sum;
            } else if (ratingStr == "единоразово" || ratingStr == "single") {
                newType = Data::RatingType::Single;
            } else if (ratingStr == "нет" || ratingStr == "none") {
                newType = Data::RatingType::None;
            } else {
                qWarning() << "[TableModelIntervals] setData: неверный тип допуска:" << ratingStr;
                return false;
            }

            if (row.ratingType != newType) {
                row.ratingType = newType;
                dataChanged_flag = true;
            }
            break;
        }

        default:
            qWarning() << "[TableModelIntervals] setData: неизвестная колонка:" << index.column();
            return false;
        }

        // 4. Если данные изменились - обновляем визуальное представление и сигнализируем
        if (dataChanged_flag) {
            // Обновляем соответствующую строку в m_visualData
            if (index.row() < m_visualData.size()) {
                Data::RowVisualData &visualRow = m_visualData[index.row()];
                visualRow.index = QString::number(row.index);
                visualRow.range = "От " + QString::number(row.min) + " до " + QString::number(row.max);
                visualRow.acceptableTime = QString::number(row.acceptableTime);

                switch(row.ratingType) {
                case Data::RatingType::Sum:
                    visualRow.ratingType = "Суммарно";
                    break;
                case Data::RatingType::Single:
                    visualRow.ratingType = "Единоразово";
                    break;
                case Data::RatingType::None:
                    visualRow.ratingType = "Нет";
                    break;
                }
            }

            // 5. Сигнализируем об изменении данных
            emit dataChanged(index, index, {Qt::EditRole, Qt::DisplayRole});

            qDebug() << "[TableModelIntervals] setData: данные обновлены, строка"
                     << index.row() << "колонка" << index.column()
                     << "новое значение:" << value;

            return true;
        }

        qDebug() << "[TableModelIntervals] setData: данные не изменились";
        return true; // Данные те же, но операция выполнена
    }

    // 6. Неподдерживаемая роль
    qWarning() << "[TableModelIntervals] setData: неподдерживаемая роль:" << role;
    return false;
}

Qt::ItemFlags TableModelIntervals::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;

    // Заголовок (первая строка) не редактируем
    if (index.row() == 0)
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable;

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

QVector<Data::RowVisualData> TableModelIntervals::toVisualData(const QVector<Data::RowData>& data) {
    QVector<Data::RowVisualData> visualData;
    for(int i = 0; i < data.size(); i++) {
        Data::RowVisualData newRow;
        newRow.index = QString::number(data.at(i).index);
        newRow.range =  "От " + QString::number(data.at(i).min)
                     + " до " + QString::number(data.at(i).max);
        newRow.acceptableTime = QString::number(data.at(i).acceptableTime);
        switch(data.at(i).ratingType) {
        case Data::RatingType::Sum:
            newRow.ratingType = "Суммарно";
            break;
        case Data::RatingType::Single:
            newRow.ratingType = "Единоразово";
            break;
        case Data::RatingType::None:
            newRow.ratingType = "Нет";
            break;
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
        Logger::logInfo("Current Preset index changed: " + QString::number(range));
        beginResetModel();

        // Создаем копию без const
        m_data.clear();
        m_data.reserve(TablePresets::m_allPresets[range].size());
        for (const auto& item : TablePresets::m_allPresets[range]) {
            m_data.append(item); // Создаст копию Data::RowData без const
        }

        m_visualData = toVisualData(m_data);

        endResetModel();
}