#ifndef STORAGEEXPORTADAPTER_H
#define STORAGEEXPORTADAPTER_H

#include "iexportdataprovider.h"
#include "unifiedinfostorage.h"
#include <QObject>

/**
 * @brief Адаптер, предоставляющий данные экспортёрам через интерфейс IExportDataProvider.
 *
 * Реализует все методы интерфейса, делегируя вызовы к UnifiedInfoStorage.
 * Позволяет отвязать экспортёры от конкретного хранилища.
 */
class StorageExportAdapter : public IExportDataProvider
{
    Q_OBJECT
public:
    explicit StorageExportAdapter(UnifiedInfoStorage *storage, QObject *parent = nullptr);

    // IExportDataProvider
    QVector<Data::LogPoint> getLogData() const override;
    QString getSn() const override;
    QString getModelDevice() const override;
    QString getCompany() const override;
    QString getLocation() const override;
    QString getResponsible() const override;
    QString getLogStartTimeString() const override;
    QString getLogEndTimeString() const override;
    QString getLogDurationString() const override;
    double getControlRangeLower(Sensors::ReadingType type) const override;
    double getControlRangeUpper(Sensors::ReadingType type) const override;
    double getMaxTemperature() const override;
    double getMinTemperature() const override;
    double getAverageTemperature() const override;
    double getMedianTemperature() const override;
    double getMaxHumidity() const override;
    double getMinHumidity() const override;
    double getAverageHumidity() const override;
    double getAverageWeightedHumidity() const override;
    QString getNormTimeString() const override;
    QString getOvercoolingTimeString() const override;
    QString getOverheatingTimeString() const override;
    QString getViolationTimeString() const override;
    bool getIsCriticalViolation() const override;
    int getTimezone() const override;
    int getMeasureInterval() const override;
    int getStartDelay() const override;
    QVector<Data::Inspection> getInspectionDateTimes() const override;

private:
    UnifiedInfoStorage *m_storage;
};

#endif // STORAGEEXPORTADAPTER_H