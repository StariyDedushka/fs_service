// src/core/viewmodels/tablemodel.h
#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <QHash>
#include "presets.h"
#include "data_structures.h"
#include "unifiedinfostorage.h"
#include "logging.h"

class TableModelIntervals : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // Q_PROPERTY(int intervalPreset READ currentPreset WRITE fillWithPresetValues)

public:
    /**
     * @brief Enum for roles that Qt/QML uses for access to data
     */


    enum CustomRoles {
        IntervalRole = Qt::UserRole + 1,    // Доступ как model.index
        TemperatureRole = Qt::UserRole + 2,   // Доступ как model.min
        ErrorRole = Qt::UserRole + 3,       // Доступ как model.allowedDuration
        ErrorTypeRole = Qt::UserRole + 4,   // Доступ как model.TableIntervals::TableIntervals::RatingType
        NormRole = Qt::UserRole + 5,		// для поиска текущего нормального диапазона
        DisplayRole = Qt::DisplayRole,   // Для TableView
    };
    Q_ENUM(CustomRoles)

    explicit TableModelIntervals(UnifiedInfoStorage *storage = nullptr, QObject *parent = nullptr);

    /**
     * @brief fill out the table header
     */
    TableIntervals::RowVisualData createHeader() const;

    int currentPreset() const { return m_currentPreset; }

    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;

    /**
     * @brief number of rows
     * @param model index parent, unused
     * @return number of rows
     */
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;

    /**
     * @brief number of columns
     * @param parent
     * @return number of columns
     */
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    /**
     * @brief allows easy access to the model's data via an index and role
     * @param index of data to access
     * @param role of data to access
     * @return data accessed
     */
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    /**
     * @brief configures role names to hash for access from qml
     * @return hash with the role names
     */
    QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief add row of data
     * @param index of data collection
     * @param temperature received from device
     * @param allowedDuration of data measurement
     * @param type of allowedDuration of data measurement
     */
    Q_INVOKABLE void addItem(const int index, const double temperature,
                             const int allowedDuration, const bool isCumulative,
                            const bool isNorm);
    /**
     * @brief removes row of data
     * @param index of data
     */
    Q_INVOKABLE void removeItem(int index);
    /**
     * @brief wipe all data
     */
    Q_INVOKABLE void clear();
    /**
     * @brief get row of data
     * @param row to get
     * @param name of role to decide what cell is returned
     * @return data from cell
     */
    Q_INVOKABLE QVariant get(int row, const QString &roleName) const;
    Q_INVOKABLE void debugInfo() const;// В публичной секции класса

    Qt::ItemFlags flags(const QModelIndex &index) const override;

public slots:
    void fillWithPresetValues(int temperature);
    void fillFromDeviceData(const QVector<TableIntervals::RangeTableEntry>& data);

signals:
    /**
     * @brief signals change in amount of rows
     */
    void countChanged();

private:
    QVector<TableIntervals::RowVisualData> toVisualData(const QVector<TableIntervals::RangeTableEntry>& data);
    QVariant headerData(int column, int role) const;

    QVector<TableIntervals::RowVisualData> m_visualData;
    QVector<TableIntervals::RangeTableEntry> m_data;
    UnifiedInfoStorage *m_storage = nullptr;
    int m_currentPreset = 0;
    const QVector<QVector<TableIntervals::RangeTableEntry>> m_presets = TablePresets::m_allPresets;
};
