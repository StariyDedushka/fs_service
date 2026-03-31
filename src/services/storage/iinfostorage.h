
#ifndef IINFOSTORAGE_H
#define IINFOSTORAGE_H

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QDebug>
#include <tuple>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQml/qqml.h>
#include <QRegularExpression>
#include "data_structures.h"
#include "logging.h"

class IInfoStorage: public QObject
{
    Q_OBJECT

public:
    Q_INVOKABLE virtual uint getTimezone() const = 0;
    Q_INVOKABLE virtual int getControlRangeLower(const QString& field) const = 0;
    Q_INVOKABLE virtual int getControlRangeUpper(const QString& field) const = 0;
    virtual QDate getVerificationDate() const = 0;
    virtual QString getModelDevice() const = 0;
    virtual QString getFwVersion() const = 0;
    virtual QString getSn() const = 0;
    virtual QDateTime getDateTime() const = 0;
    virtual QByteArray getDeviceInfo() const = 0;
    virtual int getMeasureInterval() const = 0;
<<<<<<< HEAD
<<<<<<< HEAD
=======
    virtual QVector<Data::LogPoint> getLogData() = 0;
>>>>>>> dev1
    virtual int getStartDelay() const = 0;
=======
    virtual QVector<Data::LogPoint> getLogData() = 0;
    virtual int getStartDelay() const = 0;
    virtual long getLogStartTime() = 0;
    virtual long getLogEndTime() = 0;
>>>>>>> dev1

    /**
     * @brief Setters for assigning values to variables.
     *
     */
    virtual void setTemperature(float t) = 0;
    virtual void setVerificationDate(const QDate& d) = 0;
    virtual void setModelDevice(const QString& deviceModel) = 0;
    virtual void setFwVersion(const QString& fw) = 0;
    virtual void setSn(const QString& sn) = 0;
<<<<<<< HEAD
    virtual void setMeasureInterval(int interval) = 0;
    virtual void setStartDelay(int delay) = 0;
    Q_INVOKABLE virtual void setControlRangeLower(const QString& field, int limit) = 0;
    Q_INVOKABLE virtual void setControlRangeUpper(const QString& field, int limit) = 0;
    Q_INVOKABLE virtual void setDateTime(const QDateTime& dt) = 0;
    Q_INVOKABLE virtual void setDateTime(const QString& dt) = 0;
    Q_INVOKABLE virtual void setDate(const QString& date) = 0;
    Q_INVOKABLE virtual void setTime(const QString& time) = 0;
    Q_INVOKABLE virtual void setDateTimeNow() = 0;
    Q_INVOKABLE virtual void setMeasureInterval(int minutes) = 0;
    Q_INVOKABLE virtual void setStartDelay(int minutes) = 0;
=======
    virtual void setControlRangeLower(const QString& field, int limit) = 0;
    virtual void setControlRangeUpper(const QString& field, int limit) = 0;
    virtual void setDateTime(const QDateTime& dt) = 0;
    virtual void setDateTime(const QString& dt) = 0;
    virtual void setDate(const QString& date) = 0;
    virtual void setTime(const QString& time) = 0;
    virtual void setDateTimeNow() = 0;
    virtual void setMeasureInterval(int minutes) = 0;
    virtual void setStartDelay(int minutes) = 0;
    virtual void setLogDataStart(double val) = 0;
    virtual void setLogDataEnd(double val) = 0;
    virtual void setLogTimePeriod(long start, long end) = 0;
>>>>>>> dev1
    /**
     * @brief setTimeZone
     * @param shift - timezone shift from UTC+0.
     * @details sets timezone of the device SI-3K
     */
    virtual void setTimezone(int shift) = 0;


public slots:
    virtual void setLogData(const QVector<Data::LogPoint>& data) = 0;
    Q_INVOKABLE virtual void setControlRange(const QString& field, int min, int max) = 0;
protected:
    virtual void filterLogRecords(QVector<Data::LogPoint>& data) = 0;
    virtual void decimateLogToSize(QVector<Data::LogPoint>& data) = 0;
<<<<<<< HEAD
=======
    virtual void cutLogData(QVector<Data::LogPoint>& data) = 0;
>>>>>>> dev1

signals:
    /**
     * @brief signals change in the timezoneShift parameter
     */
    void timezoneChanged();
    /**
     * @brief signals change in the current dateTime parameter
     */
    void dateTimeChanged();
    /**
     * @brief signals change in the current dateTime.time parameter
     */
    void timeChanged();
    /**
     * @brief signals change in the current dateTime.date parameter
     */
    void dateChanged();
    /**
     * @brief signals change in the current temperature control interval
     */
    void controlRangesChanged(const QString& field, int min, int max);

    /**
     * @brief signals change in the current serial number value
     */
    void snChanged();
    void intervalChanged();
    void startDelayChanged();
    void fwVersionChanged();
    void logsDataChanged(const QVector<Data::LogPoint>& logs);
<<<<<<< HEAD
=======
    void logsTimePeriodChanged();
>>>>>>> dev1

};

#endif
