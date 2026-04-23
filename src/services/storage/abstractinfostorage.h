// abstractinfostorage.h
#ifndef ABSTRACTINFOSTORAGE_H
#define ABSTRACTINFOSTORAGE_H

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <tuple>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQml/qqml.h>
#include <QRegularExpression>
#include "data_structures.h"
#include "logging.h"

class UnifiedInfoStorage: public QObject
{
    Q_OBJECT

public:
    virtual ~UnifiedInfoStorage() = default;

    // Getters
    Q_INVOKABLE virtual uint getTimezone() const = 0;
    Q_INVOKABLE virtual int getControlRangeLower(Sensors::ReadingType type) const = 0;
    Q_INVOKABLE virtual int getControlRangeUpper(Sensors::ReadingType type) const = 0;
    virtual QDate getVerificationDate() const = 0;
    virtual QString getModelDevice() const = 0;
    virtual QString getFwVersion() const = 0;
    virtual QString getSn() const = 0;
    virtual QDateTime getDateTime() const = 0;
    virtual QByteArray getDeviceInfo() const = 0;
    virtual int getMeasureInterval() const = 0;
    virtual QVector<Data::LogPoint> getLogData() = 0;
    virtual int getStartDelay() const = 0;
    virtual long getLogStartTime() = 0;
    virtual long getLogEndTime() = 0;
    virtual QString getLocation() const = 0;
    virtual QString getResponsible() const = 0;
    virtual QString getCompany() const = 0;

    // Setters
    virtual void setTemperature(float t) = 0;
    virtual void setVerificationDate(const QDate& d) = 0;
    virtual void setModelDevice(const QString& deviceModel) = 0;
    virtual void setFwVersion(const QString& fw) = 0;
    virtual void setSn(const QString& sn) = 0;
    virtual void setControlRangeLower(Sensors::ReadingType type, int limit) = 0;
    virtual void setControlRangeUpper(Sensors::ReadingType type, int limit) = 0;
    virtual void setDateTime(const QDateTime& dt) = 0;
    virtual void setDateTime(const QString& dt) = 0;
    virtual void setDate(const QString& date) = 0;
    virtual void setTime(const QString& time) = 0;
    virtual void setDateTimeNow() = 0;
    virtual void setMeasureInterval(int minutes) = 0;
    virtual void setStartDelay(int minutes) = 0;
    virtual void setLogDataRange(double from, double to) = 0;
    virtual void setLocation(const QString& location) = 0;
    virtual void setResponsible(const QString& name) = 0;
    virtual void setCompany(const QString& company) = 0;
    virtual void setLogTimePeriod(long start, long end) = 0;
    virtual void setTimezone(int shift) = 0;

public slots:
    virtual void setLogData(const QVector<Data::LogPoint>& data) = 0;
    virtual void setControlRange(Sensors::ReadingType type, int min, int max) = 0;

protected:
    virtual void filterLogRecords(QVector<Data::LogPoint>& data) = 0;
    virtual void decimateLogToSize(QVector<Data::LogPoint>& data) = 0;
    virtual void cutLogData(QVector<Data::LogPoint>& data) = 0;

signals:
    void timezoneChanged();
    void dateTimeChanged();
    void timeChanged();
    void dateChanged();
    void controlRangesChanged(Sensors::ReadingType type, int min, int max);
    void snChanged();
    void intervalChanged();
    void startDelayChanged();
    void fwVersionChanged();
    void logsDataChanged(const QVector<Data::LogPoint>& logs);
    void logsTimePeriodChanged();
};

#endif