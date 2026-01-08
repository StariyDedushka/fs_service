// src/core/viewmodels/tablemodel.h
#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <QHash>

class TableModel : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    // Роли для QML
    enum CustomRoles {
        NameRole = Qt::UserRole + 1,    // Доступ как model.name
        ValueRole = Qt::UserRole + 2,   // Доступ как model.value
        DisplayRole = Qt::DisplayRole   // Для TableView
    };
    Q_ENUM(CustomRoles)

    explicit TableModel(QObject *parent = nullptr);

    // Обязательные методы QAbstractTableModel
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // QML-доступные методы
    Q_INVOKABLE void addItem(const QString &name, const QString &value);
    Q_INVOKABLE void removeItem(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariant get(int row, const QString &roleName) const;
    Q_INVOKABLE void debugInfo() const;

signals:
    void countChanged();

private:
    struct RowData {
        QString name;
        QString value;
    };
    QVector<RowData> m_data;
};
