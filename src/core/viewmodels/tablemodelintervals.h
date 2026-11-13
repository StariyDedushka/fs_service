// tablemodelintervals.h
#ifndef TABLEMODELINTERVALS_H
#define TABLEMODELINTERVALS_H

#include <QAbstractTableModel>
#include <QVector>
#include <QHash>
#include "data_structures.h"
#include "presets.h"
#include "logging.h"

class TableModelIntervals : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum CustomRoles {
        IntervalRole = Qt::UserRole + 1,
        TemperatureRole = Qt::UserRole + 2,
        ErrorRole = Qt::UserRole + 3,
        ErrorTypeRole = Qt::UserRole + 4,
        NormRole = Qt::UserRole + 5,
        DisplayRole = Qt::DisplayRole,
    };
    Q_ENUM(CustomRoles)

    explicit TableModelIntervals(QObject *parent = nullptr);

    TableIntervals::RowVisualData createHeader() const;
    int currentPreset() const { return m_currentPreset; }
    // Full current table data — TableModelIntervals is the canonical owner of this data
    // (it always was; UnifiedInfoStorage previously kept a redundant mirror copy that
    // was never actually the source of truth). Needed by callers that must hand the
    // whole preset to the device (SerialProtocolDispatcher::writeDataToTable()).
    Q_INVOKABLE QVector<TableIntervals::RangeTableEntry> data() const { return m_data; }
    // True only after fillFromDeviceData(): the table currently shown came from the
    // device, not from a built-in preset. The SI-3K report result must not be judged
    // against a default preset.
    bool isLoadedFromDevice() const { return m_loadedFromDevice; }
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void addItem(const int index, const double temperature,
                             const int allowedDuration, const bool isCumulative,
                             const bool isNorm);
    Q_INVOKABLE void removeItem(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariant get(int row, const QString &roleName) const;
    Q_INVOKABLE void debugInfo() const;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

public slots:
    void fillWithPresetValues(int temperature);
    void fillFromDeviceData(const QVector<TableIntervals::RangeTableEntry>& data);

signals:
    void countChanged();
    void modelChanged(QVector<TableIntervals::RangeTableEntry> data);

private:
    QVector<TableIntervals::RowVisualData> toVisualData(const QVector<TableIntervals::RangeTableEntry>& data);
    QVariant headerData(int column, int role) const;

    QVector<TableIntervals::RowVisualData> m_visualData;
    QVector<TableIntervals::RangeTableEntry> m_data;
    bool m_loadedFromDevice = false;
    int m_currentPreset = 0;
    const QVector<QVector<TableIntervals::RangeTableEntry>> m_presets = TablePresets::m_allPresets;
};

#endif // TABLEMODELINTERVALS_H