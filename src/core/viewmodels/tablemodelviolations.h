// src/core/viewmodels/tablemodel.h
#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <QHash>
#include "unifiedinfostorage.h"

class TableModelViolations : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    /**
     * @brief Enum for roles that Qt/QML uses for access to data
     * @details CountedRole is used for the counted validated errors to be accessed
     * TotalRole is used for access to total acceptableTime count
     * DisplayRole is used to display in TableView
     */
    enum CustomRoles {
        CountedRole = Qt::UserRole + 1,
        TotalRole = Qt::UserRole + 2,
        DisplayRole = Qt::DisplayRole,
    };
    Q_ENUM(CustomRoles)

    explicit TableModelViolations(UnifiedInfoStorage *storage = nullptr, QObject *parent = nullptr);

    /**
     * @brief fill out the table header
     */
    void createHeader();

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
     * @param data validated acceptableTime count
     * @param total data acceptableTime count
     */
    Q_INVOKABLE void addItem(const QString &counted, const QString &total);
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
    struct RowDisplay {
        QString counted;
        QString total;
    };

    UnifiedInfoStorage *m_storage = nullptr;
    QVector<RowDisplay> m_data;
};
