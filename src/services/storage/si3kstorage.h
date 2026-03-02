#ifndef SI3KINFOSTORAGE_H
#define SI3KINFOSTORAGE_H

#include "iinfostorage.h"
#include "logging.h"

class Si3kInfoStorage: public IInfoStorage
{
    Q_OBJECT
    QML_ELEMENT
    // QML_SINGLETON
    Q_PROPERTY(uint timezoneShift READ getTimezone WRITE setTimezone NOTIFY timezoneChanged)
    Q_PROPERTY(QDateTime dateTime READ getDateTime WRITE setDateTime NOTIFY dateTimeChanged)
    Q_PROPERTY(int rangeLower READ getControlRangeLower NOTIFY controlRangesChanged)
    Q_PROPERTY(int rangeUpper READ getControlRangeUpper NOTIFY controlRangesChanged)

signals:
    /**
     * @brief timezoneChanged signals change in the timezoneShift parameter
     */
    void timezoneChanged();
    /**
     * @brief dateTimeChanged signals change in the current dateTime parameter
     */
    void dateTimeChanged();
    /**
     * @brief timeChanged signals change in the current dateTime.time parameter
     */
    void timeChanged();
    /**
     * @brief timeChanged signals change in the current dateTime.date parameter
     */
    void dateChanged();
    /**
     * @brief controlRangeChanged signals change in the current temperature control interval
     */
    void controlRangesChanged();
public:
    ~Si3kInfoStorage() = default;

    Q_INVOKABLE uint getTimezone() const override;
    Q_INVOKABLE int getControlRangeLower() override;
    Q_INVOKABLE int getControlRangeUpper() override;
    QDate getVerificationDate() override;
    QString getModelDevice() override;
    QString getFwVersion() override;
    QString getSnDevice() override;
    QDateTime getDateTime() override;
    QByteArray getDeviceInfo() override;

    /**
     * @brief Setters for assigning values to variables.
     *
     */
    void setTemperature(float t) override;
    void setVerificationDate(const QDate& d) override;
    void setModelDevice(const QString& deviceModel) override;
    void setFwVersion(const QString& fw) override;
    void setSn(const QString& sn) override;
    Q_INVOKABLE void setDateTime(const QDateTime& dt) override;
    Q_INVOKABLE void setDateTime(const QString& dt) override;
    Q_INVOKABLE void setDate(const QString& date) override;
    Q_INVOKABLE void setTime(const QString& time) override;
    Q_INVOKABLE void setDateTimeNow() override;
    /**
     * @brief setTimeZone
     * @param shift - timezone shift from UTC+0.
     * @details sets timezone of the device SI-3K
     */
    void setTimezone(int shift) override;


public slots:
    void setControlRange(const std::pair<int, int>& range) override;

private:
    Si3kInfoStorage() = default;
    Si3kInfoStorage(const Si3kInfoStorage&) = delete;
    Si3kInfoStorage& operator = (const Si3kInfoStorage) = delete;

    static Si3kInfoStorage *instancePtr;
    float temperature = 0.0;
    std::pair<int, int> currentRange;
    uint utcTimezoneShift;

    QDate VerificationDate;
    QString ModelDevice;
    QString fwVersion;
    QString snDevice;
    QDateTime dateTime;
    QByteArray deviceInfo;
};

#endif
