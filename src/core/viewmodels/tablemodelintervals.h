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
    // Роли для QML
    enum CustomRoles {
        IntervalRole = Qt::UserRole + 1,    // Доступ как model.interval
        TemperatureRole = Qt::UserRole + 2,   // Доступ как model.temperature
        ErrorRole = Qt::UserRole + 3,       // Доступ как model.error
        ErrorTypeRole = Qt::UserRole + 4,   // Доступ как model.errorType
        DisplayRole = Qt::DisplayRole,   // Для TableView
    };
    Q_ENUM(CustomRoles)

    explicit TableModelIntervals(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void addItem(const QString &name, const QString &value,
                             const QString &error, const QString &errorType);
    Q_INVOKABLE void removeItem(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariant get(int row, const QString &roleName) const;
    Q_INVOKABLE void debugInfo() const;

signals:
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
