#ifndef DEVICEINFOSTORAGE_H
#define DEVICEINFOSTORAGE_H

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QDebug>
#include <tuple>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQml/qqml.h>
#include <QRegularExpression>
#include "logging.h"

class DeviceInfoStorage: public QObject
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
    ~DeviceInfoStorage() = default;
    static DeviceInfoStorage* create(QQmlEngine*, QJSEngine*) {
        return new DeviceInfoStorage();
    }
    static DeviceInfoStorage* instance();
    /**
     * @brief Getters for retrieving stored variables.
     *
     */
    bool isInnerSensor();
    float getTemperature();
    float getHumid();
    uint8_t getVolumeLevel();
    uint8_t getRangeValue();
    uint32_t getBlockSizeValue();
    Q_INVOKABLE uint getTimezone() const;
    Q_INVOKABLE int getControlRangeLower();
    Q_INVOKABLE int getControlRangeUpper();
    QDate getVerificationDate();
    QString getModelDevice();
    QString getDataBasePath();
    QString getCsvPath();
    QString getPdfPath();
    QString getFwVersion();
    QString getSnDevice();
    QDateTime getDateTime();
    QDateTime getFromDateDB();
    QDate getDate();
    QTime getTime();
    QDateTime getToDateDB();
    QByteArray getDeviceInfo();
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
    void setTemperature(float t);
    void setHumid(float h);
    void setVolumeLevel(uint8_t level);
    void setBlockSizeValue(uint32_t size);
    void setVerificationDate(QDate d);
    void setModelDevice(QString deviceModel);
    void setDataBasePath(QString path);
    void setCsvPath(QString path);
    void setPdfPath(QString path);
    void setFwVersion(QString fw);
    void setSnDevice(QString sn);
    Q_INVOKABLE void setDateTime(QDateTime dt);
    Q_INVOKABLE void setDateTime(const QString& dt);
    Q_INVOKABLE void setDate(const QString& date);
    Q_INVOKABLE void setTime(const QString& time);
    Q_INVOKABLE void setDateTimeNow();
    void setFromDateDB(QDateTime from);
    void setToDateDB(QDateTime to);
    void setDeviceInfo(QByteArray Info);
    void setDataBlock(QByteArray db);
    void setRangeValue(uint8_t range);
    void setControlSettings(bool* array);
    /**
     * @brief setTimeZone
     * @param shift - timezone shift from UTC+0.
     * @details sets timezone of the device SI-3K
     */
    void setTimezone(int shift);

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

public slots:
    void setControlRange(std::pair<int, int> range);

private:
    DeviceInfoStorage() = default;
    DeviceInfoStorage(const DeviceInfoStorage&) = delete;
    DeviceInfoStorage& operator = (const DeviceInfoStorage) = delete;

    // == == = == = == = == = == = == = == = == = == = == = == = == = == = == = == = == = == =  == 

    static DeviceInfoStorage *instancePtr;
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
    uint8_t VolumeLevel = 0;
    uint8_t RangeValue = 0;
    std::pair<int, int> currentRange;
    uint32_t BlockSizeValue = 0;
    uint utcTimezoneShift = 0;

    QDate VerificationDate;
    QString ModelDevice;
    QString fwVersion;
    QString snDevice;
    QString AdobePath;
    QString DBasePath;
    QString CsvPath;
    QString PdfPath;
    QDateTime dateTime;
    QDateTime FromDB;
    QDateTime ToDB;
    QByteArray DataBlock;
    QByteArray deviceInfo;
};

#endif // DEVICEINFOSTORAGE_H
