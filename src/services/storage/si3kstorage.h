#ifndef SI3KINFOSTORAGE_H
#define SI3KINFOSTORAGE_H

#include "abstractinfostorage.h"
#include "logging.h"

class Si3kInfoStorage: public AbstractInfoStorage
{
    Q_OBJECT
    QML_ELEMENT
    // QML_SINGLETON
    Q_PROPERTY(uint timezoneShift READ getTimezone WRITE setTimezone NOTIFY timezoneChanged)
    Q_PROPERTY(QDateTime dateTime READ getDateTime WRITE setDateTime NOTIFY dateTimeChanged)

public:
    Si3kInfoStorage() = default;
    ~Si3kInfoStorage() = default;

    Q_INVOKABLE uint getTimezone() const override { return utcTimezoneShift; }
    Q_INVOKABLE int getControlRangeLower(const QString& field) const override { return currentRanges[field].first; }
    Q_INVOKABLE int getControlRangeUpper(const QString& field) const override { return currentRanges[field].second; }
    QDate getVerificationDate() const override { return VerificationDate; }
    Q_INVOKABLE QString getModelDevice() const override { return ModelDevice; }
    Q_INVOKABLE QString getFwVersion() const override { return fwVersion; }
    Q_INVOKABLE QString getSn() const override { return snDevice; }
    QDateTime getDateTime() const override { return dateTime; }
    QByteArray getDeviceInfo() const override { return deviceInfo; }
<<<<<<< HEAD
<<<<<<< HEAD
<<<<<<< HEAD
    int getMeasureInterval() const override { return measureTimeInterval; }
    int getStartDelay() const override { return startDelay; }
=======
    Q_INVOKABLE int getMeasureInterval() const override { return measureTimeInterval; }
    Q_INVOKABLE int getStartDelay() const override { return measureStartDelay; }
    QVector<Data::LogPoint> getLogData() override { return logs; }
>>>>>>> dev1
=======
=======
>>>>>>> dev1
    Q_INVOKABLE int getMeasureInterval() const override { return measureTimeInterval; }
    Q_INVOKABLE int getStartDelay() const override { return measureStartDelay; }
    QVector<Data::LogPoint> getLogData() override { return logs; }
    Q_INVOKABLE long getLogStartTime() override { return logStartTime; }
    Q_INVOKABLE long getLogEndTime() override { return logEndTime; }
<<<<<<< HEAD
>>>>>>> dev1
=======
    Q_INVOKABLE QString getLocation() const override { return location; }
    Q_INVOKABLE QString getResponsible() const override { return responsible; }
    Q_INVOKABLE QString getCompany() const override { return companyName; }
>>>>>>> dev1

    /**
     * @brief Setters for assigning values to variables.
     *
     */
    void setTemperature(float t) override;
    void setVerificationDate(const QDate& d) override;
    void setModelDevice(const QString& deviceModel) override;
    void setFwVersion(const QString& fw) override;
    void setSn(const QString& sn) override;
    Q_INVOKABLE void setControlRangeLower(const QString& field, int limit) override;
    Q_INVOKABLE void setControlRangeUpper(const QString& field, int limit) override;
    Q_INVOKABLE void setDateTime(const QDateTime& dt) override;
    Q_INVOKABLE void setDateTime(const QString& dt) override;
    Q_INVOKABLE void setDate(const QString& date) override;
    Q_INVOKABLE void setTime(const QString& time) override;
    Q_INVOKABLE void setDateTimeNow() override;
<<<<<<< HEAD
<<<<<<< HEAD
<<<<<<< HEAD
    Q_INVOKABLE void setMeasureInterval(int interval) override;
    Q_INVOKABLE void setStartDelay(int delay) override;
=======
    Q_INVOKABLE void setMeasureInterval(int minutes) override;
    Q_INVOKABLE void setStartDelay(int minutes) override;
>>>>>>> dev1
=======
    Q_INVOKABLE void setMeasureInterval(int minutes) override;
    Q_INVOKABLE void setStartDelay(int minutes) override;
    Q_INVOKABLE void setLogDataStart(double val) override;
    Q_INVOKABLE void setLogDataEnd(double val) override;
    Q_INVOKABLE void setLogTimePeriod(long start, long end) override;
>>>>>>> dev1
=======
    Q_INVOKABLE void setMeasureInterval(int minutes) override;
    Q_INVOKABLE void setStartDelay(int minutes) override;
    Q_INVOKABLE void setLogTimePeriod(long start, long end) override;
    Q_INVOKABLE void setLogDataRange(double from, double to) override;
    Q_INVOKABLE void setLocation(const QString& place) override;
    Q_INVOKABLE void setResponsible(const QString& name) override;
    Q_INVOKABLE void setCompany(const QString& company) override;
>>>>>>> dev1
    /**
     * @brief setTimeZone
     * @param shift - timezone shift from UTC+0.
     * @details sets timezone of the device SI-3K
     */
    void setTimezone(int shift) override;


public slots:
    void setLogData(const QVector<Data::LogPoint>& data) override;
    Q_INVOKABLE void setControlRange(const QString& field, int min, int max) override;

private:
    void filterLogRecords(QVector<Data::LogPoint>& data) override;
    void decimateLogToSize(QVector<Data::LogPoint>& data) override;
<<<<<<< HEAD
<<<<<<< HEAD
=======
    void cutLogData(QVector<Data::LogPoint>& data) override;
>>>>>>> dev1
=======
    void cutLogData(QVector<Data::LogPoint>& data) override;
>>>>>>> dev1
    float temperature = 0.0;
    QMap<QString, std::pair<int, int>> currentRanges;
    uint utcTimezoneShift;
    long logStartTime;
    long logEndTime;
    double logDataStart = 0;
    double logDataEnd = 1;

    int measureTimeInterval = 1;
<<<<<<< HEAD
<<<<<<< HEAD
<<<<<<< HEAD
    int startDelay = 15;
=======
    QVector<Data::LogPoint> logs;
    int measureStartDelay = 15;
>>>>>>> dev1
=======
    QVector<Data::LogPoint> logs;
    QVector<Data::LogPoint> logsFiltered;
    int measureStartDelay = 15;
>>>>>>> dev1
=======
    QVector<Data::LogPoint> logs;
    QVector<Data::LogPoint> logsFiltered;
    int measureStartDelay = 15;
>>>>>>> dev1
    QDate VerificationDate;
    QString ModelDevice;
    QString fwVersion;
    QString snDevice;
    QString responsible;
    QString companyName;
    QString location;
    QDateTime dateTime;
    QByteArray deviceInfo;
};

#endif
