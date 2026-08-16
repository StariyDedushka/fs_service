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

    // Метаданные устройства
    virtual QString getSn() const = 0;
    virtual QString getModelDevice() const = 0;
    virtual QString getCompany() const = 0;
    virtual QString getLocation() const = 0;
    virtual QString getResponsible() const = 0;

    // Временные метки
    virtual QString getLogStartTimeString() const = 0;
    virtual QString getLogEndTimeString() const = 0;
    virtual QString getLogDurationString() const = 0;

    // Диапазоны контроля
    virtual double getControlRangeLower(Sensors::ReadingType type) const = 0;
    virtual double getControlRangeUpper(Sensors::ReadingType type) const = 0;

    // Статистика
    virtual double getMaxTemperature() const = 0;
    virtual double getMinTemperature() const = 0;
    virtual double getAverageTemperature() const = 0;
    virtual double getMedianTemperature() const = 0;
    virtual double getMaxHumidity() const = 0;
    virtual double getMinHumidity() const = 0;
    virtual double getAverageHumidity() const = 0;
    virtual double getAverageWeightedHumidity() const = 0;

    // Нарушения
    virtual QString getNormTimeString() const = 0;
    virtual QString getOvercoolingTimeString() const = 0;
    virtual QString getOverheatingTimeString() const = 0;
    virtual QString getViolationTimeString() const = 0;
    virtual bool getIsCriticalViolation() const = 0;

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