#ifndef INFO1XX_H
#define INFO1XX_H

#include "iinfostorage.h"

class InfoStorage1xx: public IInfoStorage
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
    InfoStorage1xx();
    ~InfoStorage1xx() = default;
    /**
     * @brief Getters for retrieving stored variables.
     *
     */
public:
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
    virtual void setTimezone(int shift) override;


public slots:
    virtual void setControlRange(const std::pair<int, int>& range) override;
    bool isInnerSensor();
    float getTemperature();
    float getHumid();
    uint8_t getVolumeLevel();
    uint8_t getRangeValue();
    uint32_t getBlockSizeValue();
    QByteArray getDataBlock();
    bool* getControlSettings();

    /**
     * @brief getRangeFor211
     * @return InTempLowerControl,InTempUpperControl,InHumidLowerControl,InHumidUpperControl,
     *         OutTempLowerControl,OutTempUpperControl,OutHumidLowerControl,OutHumidUpperControl
     */
    std::tuple<int8_t, int8_t, uint8_t, uint8_t,int8_t, int8_t, uint8_t, uint8_t> getRangeFor211();

    /**
     * @brief Setters for assigning values to variables.
     *
     */
    void setHumid(float h);
    void setVolumeLevel(uint8_t level);
    void setBlockSizeValue(uint32_t size);
    void setVerificationDate(QDate d);
    void setModelDevice(QString deviceModel);
    void setFwVersion(QString fw);
    void setSn(QString sn);
    void setFromDateDB(QDateTime from);
    void setToDateDB(QDateTime to);
    void setDeviceInfo(QByteArray Info);
    void setDataBlock(QByteArray db);
    void setRangeValue(uint8_t range);
    void setControlSettings(bool* array);

    /**
     * @brief Sets the range for sensor 211.
     *
     * Configures the acceptable ranges for temperature and humidity for inner and outer sensors.
     *
     * @param InTempLower Inner sensor's lower bound for temperature.
     * @param InTempUpper Inner sensor's upper bound for temperature.
     * @param InHumidLower Inner sensor's lower bound for humidity.
     * @param InHumidUpper Inner sensor's upper bound for humidity.
     * @param OutTempLower Outer sensor's lower bound for temperature.
     * @param OutTempUpper Outer sensor's upper bound for temperature.
     * @param OutHumidLower Outer sensor's lower bound for humidity.
     * @param OutHumidUpper Outer sensor's upper bound for humidity.
     */
    void setRangeFor211(int8_t InTempLower, int8_t InTempUpper, uint8_t InHumidLower, uint8_t InHumidUpper,
                        int8_t OutTempLower, int8_t OutTempUpper, uint8_t OutHumidLower, uint8_t OutHumidUpper);
    void setSensorType211(bool isInner);

private:
    bool controlSettings[9]{false};
    bool isInSensor = true;
    float temperature = 0.0;
    float humids = 0.0;
    int8_t InTempLowerControl;
    int8_t InTempUpperControl;
    int8_t OutTempLowerControl;
    int8_t OutTempUpperControl;
    uint8_t InHumidLowerControl;
    uint8_t InHumidUpperControl;
    uint8_t OutHumidLowerControl;
    uint8_t OutHumidUpperControl;
    uint8_t VolumeLevel;
    uint8_t RangeValue;
    std::pair<int, int> currentRange;
    uint32_t BlockSizeValue;
    uint utcTimezoneShift;

    QDate VerificationDate;
    QString ModelDevice;
    QString fwVersion;
    QString snDevice;
    QDateTime dateTime;
    QByteArray DataBlock;
    QByteArray deviceInfo;
};

#endif // DEVICEINFOSTORAGE_H
