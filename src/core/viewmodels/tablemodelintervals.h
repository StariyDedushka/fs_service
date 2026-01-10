// src/core/viewmodels/tablemodel.h
#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <QHash>

class TableModelIntervals : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    /**
     * @brief Enum for roles that Qt/QML uses for access to data
     */
    enum CustomRoles {
        IntervalRole  =  Qt::UserRole  +  1,    // Доступ как model.interval
        TemperatureRole  =  Qt::UserRole  +  2,   // Доступ как model.temperature
        ErrorRole  =  Qt::UserRole  +  3,       // Доступ как model.error
        ErrorTypeRole  =  Qt::UserRole  +  4,   // Доступ как model.errorType
        DisplayRole  =  Qt::DisplayRole,   // Для TableView
    };
    Q_ENUM(CustomRoles)

    explicit TableModelIntervals(QObject *parent  =  nullptr);

    /**
     * @brief fill out the table header
     */
    void createHeader();

    /**
     * @brief number of rows
     * @param model index parent, unused
     * @return number of rows
     */
    int rowCount(const QModelIndex &parent  =  QModelIndex()) const override;

    /**
     * @brief number of columns
     * @param parent
     * @return number of columns
     */
    int columnCount(const QModelIndex &parent  =  QModelIndex()) const override;

    /**
     * @brief allows easy access to the model's data via an index and role
     * @param index of data to access
     * @param role of data to access
     * @return data accessed
     */
    QVariant data(const QModelIndex &index, int role  =  Qt::DisplayRole) const override;

    /**
     * @brief configures role names to hash for access from qml
     * @return hash with the role names
     */
    QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief add row of data
     * @param interval of data collection
     * @param temperature received from device
     * @param error of data measurement
     * @param type of error of data measurement
     */
    Q_INVOKABLE void addItem(const QString &interval, const QString &temperature,
                             const QString &error, const QString &errorType);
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
    Q_INVOKABLE void debugInfo() const;

signals:
    /**
     * @brief signals change in amount of rows
     */
    void countChanged();

private:
    struct RowData {
        QString interval;
        QString temperature;
        QString error;
        QString errorType;

    };


    QVector<RowData> m_data;
};
