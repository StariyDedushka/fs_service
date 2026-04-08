#ifndef INFO1XX_H
#define INFO1XX_H

#include "abstractinfostorage.h"

class InfoStorage1xx: public AbstractInfoStorage
{
    Q_OBJECT
    QML_ELEMENT
    // QML_SINGLETON
    Q_PROPERTY(uint timezoneShift READ getTimezone WRITE setTimezone NOTIFY timezoneChanged)
    Q_PROPERTY(QDateTime dateTime READ getDateTime WRITE setDateTime NOTIFY dateTimeChanged)


public:
    InfoStorage1xx() = default;
    ~InfoStorage1xx() = default;
    /**
     * @brief Getters for retrieving stored variables.
     *
     */
public:
    Q_INVOKABLE uint getTimezone() const override { return utcTimezoneShift; }
    Q_INVOKABLE int getControlRangeLower(const QString& field) const override { return currentRanges[field].first; }
    Q_INVOKABLE int getControlRangeUpper(const QString& field) const override { return currentRanges[field].second; }
    QDate getVerificationDate() const override { return VerificationDate; }
    QString getModelDevice() const override { return ModelDevice; }
    QString getFwVersion() const override { return fwVersion; }
    QString getSn() const override { return snDevice; }
    QDateTime getDateTime() const override { return dateTime; }
    QByteArray getDeviceInfo() const override { return deviceInfo; }
    int getMeasureInterval() const override { return measureTimeInterval; }
<<<<<<< HEAD
<<<<<<< HEAD
<<<<<<< HEAD
    int getStartDelay() const override { return startDelay; }
=======
    int getStartDelay() const override { return measureStartDelay; }
    QVector<Data::LogPoint> getLogData() override { return logs; }
>>>>>>> dev1
=======
=======
>>>>>>> dev1
    int getStartDelay() const override { return measureStartDelay; }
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
    void setLogTimePeriod(long start, long end) override;
>>>>>>> dev1
=======
    Q_INVOKABLE void setMeasureInterval(int minutes) override;
    Q_INVOKABLE void setStartDelay(int minutes) override;
    void setLogTimePeriod(long start, long end) override;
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
    virtual void setTimezone(int shift) override;


public slots:
    Q_INVOKABLE void setControlRange(const QString& field, int min, int max) override;
    bool isInnerSensor() const { return isInSensor; }
    float getTemperature() const { return temperature; }
    float getHumid() const { return humids; }
    uint8_t getVolumeLevel() const { return VolumeLevel; }
    uint8_t getRangeValue() const { return RangeValue; }
    uint32_t getBlockSizeValue() const { return BlockSizeValue; }
    QByteArray getDataBlock() const { return DataBlock; }
    bool* getControlSettings() { return controlSettings; }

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
    void setDeviceInfo(const QByteArray& Info);
    void setDataBlock(const QByteArray& db);
    void setRangeValue(uint8_t range);
    void setControlSettings(bool* array);
    void setLogData(const QVector<Data::LogPoint>& data) override;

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
    void filterLogRecords(QVector<Data::LogPoint>& data) override;
    void decimateLogToSize(QVector<Data::LogPoint>& data) override;
<<<<<<< HEAD
<<<<<<< HEAD
=======
    void cutLogData(QVector<Data::LogPoint>& data) override;
    void setLogDataStart(double val) override;
    void setLogDataEnd(double val) override;
>>>>>>> dev1
=======
    void cutLogData(QVector<Data::LogPoint>& data) override;
>>>>>>> dev1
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
    QMap<QString, std::pair<int, int>> currentRanges;
    uint32_t BlockSizeValue;
    uint utcTimezoneShift;
    int measureTimeInterval = 1;
<<<<<<< HEAD
<<<<<<< HEAD
<<<<<<< HEAD
    int startDelay = 15;
=======
    int measureStartDelay = 15;
>>>>>>> dev1

    QVector<Data::LogPoint> logs;
=======
    int measureStartDelay = 15;
    long logStartTime;
    long logEndTime;
    double logDataStart = 0;
    double logDataEnd = 1;

    QVector<Data::LogPoint> logs;
    QVector<Data::LogPoint> logsFiltered;
>>>>>>> dev1
=======
    int measureStartDelay = 15;
    long logStartTime;
    long logEndTime;
    double logDataStart = 0;
    double logDataEnd = 1;

    QVector<Data::LogPoint> logs;
    QVector<Data::LogPoint> logsFiltered;
>>>>>>> dev1
    QDate VerificationDate;
    QString ModelDevice;
    QString fwVersion;
    QString snDevice;
    QString responsible;
    QString companyName;
    QString location;
    QDateTime dateTime;
    QByteArray DataBlock;
    QByteArray deviceInfo;
};

#endif // DEVICEINFOSTORAGE_H
