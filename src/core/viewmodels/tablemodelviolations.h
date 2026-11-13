// src/core/viewmodels/tablemodelviolations.h
#ifndef TABLEMODELVIOLATIONS_H
#define TABLEMODELVIOLATIONS_H

#include <QAbstractTableModel>
#include <QVector>
#include <QHash>
#include "data_structures.h"
#include "tablemodelintervals.h"
#include "logging.h"

class TableModelViolations : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum CustomRoles {
        TimeStreakRole = Qt::UserRole + 1,
        TimeTotalRole = Qt::UserRole + 2,
        DisplayRole = Qt::DisplayRole,
    };
    Q_ENUM(CustomRoles)

    explicit TableModelViolations(TableModelIntervals *intervals = nullptr, QObject *parent = nullptr);

    TableViolations::RowVisualData createHeader() const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void addItem(const int index, const int timeStreak, const int timeTotal);
    Q_INVOKABLE void removeItem(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariant get(int row, const QString &roleName) const;
    Q_INVOKABLE void debugInfo() const;

    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    Q_INVOKABLE void fillFromModel(const QVector<TableViolations::ViolationCounters>& data);

    // Per-range violation vs. its configured tolerance (TableModelIntervals'
    // allowedDuration/isCumulative), i.e. "did any range stay out of bounds longer
    // than allowed" -- not "is any single reading currently out of range" (that's
    // DeviceStatus::checkForViolation(), a different, unrelated check used by the
    // live display's alarm indicator). Ranges and violation counters are parallel
    // arrays (device returns one counter per configured range, same order) --
    // mirrors the comparison the old, pre-refactor UnifiedInfoStorage::
    // checkForExceedingViolations() made (confirmed dead code at the time, never
    // actually reachable from anywhere) but fixes that version's missing-braces bug
    // (its "emit" ran unconditionally regardless of the else-if condition).
    // True when both the device's range table and its violation counters are present.
    // Until then the report must not claim НОРМА/НАРУШЕНИЕ -- the dynamic tolerance
    // table stored in the device is what defines the result.
    bool hasViolationData() const;
    bool hasCriticalViolation() const;

signals:
    void countChanged();
    void calculated();

private:
    QVector<TableViolations::RowVisualData> toVisualData(const QVector<TableViolations::ViolationCounters>& data);
    QVariant headerData(int column, int role) const;

    QVector<TableViolations::RowVisualData> m_visualData;
    QVector<TableViolations::ViolationCounters> m_data;
    TableModelIntervals *m_intervals;
};

#endif // TABLEMODELVIOLATIONS_H