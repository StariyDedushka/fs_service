// iexportdataprovider.h
#ifndef IEXPORTDATAPROVIDER_H
#define IEXPORTDATAPROVIDER_H

#include <QObject>
#include <QVector>
#include <QDateTime>
#include "data_structures.h"


class IExportDataProvider : public QObject
{
    Q_OBJECT
public:
    explicit IExportDataProvider(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IExportDataProvider() = default;

    // Данные для таблиц и графиков
    virtual QVector<Data::LogPoint> getLogData() const = 0;
    // Data used only to DRAW charts (decimated is fine). Reports that print values
    // (xlsx tables, journal means, statistics) must keep using getLogData(), which is
    // full-resolution for the selected period. Defaults to getLogData() for providers
    // that have no separate chart sample.
    virtual QVector<Data::LogPoint> getChartLogData() const { return getLogData(); }

    // Метаданные устройства
    virtual QString getSn() const = 0;
    virtual QString getModelDevice() const = 0;
    virtual QString getCompany() const = 0;
    virtual QString getLocation() const = 0;
    virtual QString getResponsible() const = 0;
    virtual QString getNextCalibrationDate() const = 0;
    virtual bool getIsExternalSensor() const = 0;

    // Временные метки
    virtual QString getLogStartTimeString() const = 0;
    virtual QString getLogEndTimeString() const = 0;
    virtual QString getLogDurationString() const = 0;

    // Диапазоны контроля
    virtual double getControlRangeLower(Sensors::ReadingType type) const = 0;
    virtual double getControlRangeUpper(Sensors::ReadingType type) const = 0;

    // Статистика. external=true selects the external-sensor columns; default false
    // preserves every pre-existing call site's behavior (see LogProcessor).
    virtual double getMaxTemperature(bool external = false) const = 0;
    virtual double getMinTemperature(bool external = false) const = 0;
    virtual double getAverageTemperature(bool external = false) const = 0;
    virtual double getMedianTemperature(bool external = false) const = 0;
    virtual double getMaxHumidity(bool external = false) const = 0;
    virtual double getMinHumidity(bool external = false) const = 0;
    virtual double getAverageHumidity(bool external = false) const = 0;
    virtual double getAverageWeightedHumidity(bool external = false) const = 0;

    // Нарушения
    virtual QString getNormTimeString() const = 0;
    virtual QString getOvercoolingTimeString() const = 0;
    virtual QString getOverheatingTimeString() const = 0;
    virtual QString getViolationTimeString() const = 0;
    virtual QString getUnderHumidTimeString() const = 0;
    virtual QString getOverHumidTimeString() const = 0;
    virtual bool getIsCriticalViolation() const = 0;
    // False until the device's dynamic tolerance table AND its violation counters have
    // been read. The SI-3K report must print "НЕТ ДАННЫХ" instead of guessing НОРМА.
    virtual bool getViolationDataReady() const { return true; }
    // Minutes outside the norm range (diagnostics; NOT the report verdict -- the
    // verdict comes from the device's per-range allowedDuration table).
    virtual qint64 getViolationMinutes() const { return 0; }

    // Специфичные для протоколов параметры
    virtual int getTimezone() const = 0;
    virtual int getMeasureInterval() const = 0;
    virtual int getStartDelay() const = 0;

    // Инспекции
    virtual QVector<Data::Inspection> getInspectionDateTimes() const = 0;

signals:
    void dataChanged();
};

#endif