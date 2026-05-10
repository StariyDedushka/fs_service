// unifiedinfostorage.h
#ifndef UNIFIEDINFOSTORAGE_H
#define UNIFIEDINFOSTORAGE_H

#include <memory>
#include "logging.h"
#include <QtQml/QtQml>
#include "logprocessor.h"
#include "data_structures.h"

class UnifiedInfoStorage : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // Основные свойства
    Q_PROPERTY(uint timezoneShift READ getTimezone WRITE setTimezone NOTIFY timezoneChanged)
    Q_PROPERTY(QString modelDevice READ getModelDevice NOTIFY activeDeviceChanged)
    Q_PROPERTY(QString fwVersion READ getFwVersion NOTIFY fwVersionChanged)
    Q_PROPERTY(QString sn READ getSn NOTIFY snChanged)
    Q_PROPERTY(QDateTime dateTime READ getDateTime WRITE setDateTime NOTIFY dateTimeChanged)
    Q_PROPERTY(QDate verificationDate READ getVerificationDate WRITE setVerificationDate)
    Q_PROPERTY(QByteArray deviceInfo READ getDeviceInfo WRITE setDeviceInfo)

    // Свойства измерений
    Q_PROPERTY(int measureInterval READ getMeasureInterval WRITE setMeasureInterval NOTIFY intervalChanged)
    Q_PROPERTY(int startDelay READ getStartDelay WRITE setStartDelay NOTIFY startDelayChanged)
    Q_PROPERTY(float temperature READ getTemperature WRITE setTemperature)
    Q_PROPERTY(float humid READ getHumid WRITE setHumid)

    // Свойства логов
    Q_PROPERTY(QString logStartTime READ getLogStartTimeString NOTIFY logsStartTimeChanged)
    Q_PROPERTY(QString logEndTime READ getLogEndTimeString NOTIFY logsEndTimeChanged)
    Q_PROPERTY(QString logDuration READ getLogDurationString)
    Q_PROPERTY(QString logCutStartTime READ getLogCutStartTimeString NOTIFY logsStartTimeChanged)
    Q_PROPERTY(QString logCutEndTime READ getLogCutEndTimeString NOTIFY logsEndTimeChanged)

    // Свойства статистики
    Q_PROPERTY(float minTemperature READ getMinTemperature)
    Q_PROPERTY(float maxTemperature READ getMaxTemperature)
    Q_PROPERTY(float averageTemperature READ getAverageTemperature)
    Q_PROPERTY(float medianTemperature READ getMedianTemperature)

    // Свойства времени состояний
    Q_PROPERTY(QString violationTime READ getViolationTimeString)
    Q_PROPERTY(QString overcoolingTime READ getOvercoolingTimeString)
    Q_PROPERTY(QString overheatingTime READ getOverheatingTimeString)
    Q_PROPERTY(QString normTime READ getNormTimeString)
    Q_PROPERTY(QString underHumidTime READ getUnderHumidTimeString)
    Q_PROPERTY(QString overHumidTime READ getOverHumidTimeString)
    Q_PROPERTY(QString measureIntervalString READ getMeasureIntervalString)
    Q_PROPERTY(QString startDelayString READ getStartDelayString)

    // Свойства местоположения и организации
    Q_PROPERTY(QString location READ getLocation WRITE setLocation)
    Q_PROPERTY(QString responsible READ getResponsible WRITE setResponsible)
    Q_PROPERTY(QString company READ getCompany WRITE setCompany)

    // Свойства для 102
    Q_PROPERTY(uint8_t volumeLevel READ getVolumeLevel WRITE setVolumeLevel)
    Q_PROPERTY(uint8_t rangeValue READ getRangeValue WRITE setRangeValue)
    Q_PROPERTY(uint32_t blockSizeValue READ getBlockSizeValue WRITE setBlockSizeValue)
    Q_PROPERTY(QByteArray dataBlock READ getDataBlock WRITE setDataBlock)
    Q_PROPERTY(bool isInnerSensor READ isInnerSensor)

    // Свойства контрольных диапазонов
    Q_PROPERTY(int innerTempLower READ getInnerTempLower)
    Q_PROPERTY(int innerTempUpper READ getInnerTempUpper)
    Q_PROPERTY(int outerTempLower READ getOuterTempLower)
    Q_PROPERTY(int outerTempUpper READ getOuterTempUpper)
    Q_PROPERTY(int innerHumidLower READ getInnerHumidLower)
    Q_PROPERTY(int innerHumidUpper READ getInnerHumidUpper)
    Q_PROPERTY(int outerHumidLower READ getOuterHumidLower)
    Q_PROPERTY(int outerHumidUpper READ getOuterHumidUpper)
    Q_PROPERTY(bool controlStatus READ getControlStatus)

    // Свойства лог-данных
    Q_PROPERTY(QVector<Data::LogPoint> logData READ getLogData NOTIFY logsDataChanged)

public:
    UnifiedInfoStorage();
    explicit UnifiedInfoStorage(std::unique_ptr<LogProcessor> processor);
    ~UnifiedInfoStorage() = default;

    // Управление процессором логов (Bridge)
    void setLogProcessor(std::unique_ptr<LogProcessor> processor);
    LogProcessor* logProcessor() const { return m_processor.get(); }

    // Getters
    uint getTimezone() const { return m_timezoneShift; }

    // Эти методы остаются Q_INVOKABLE для совместимости с C++ кодом
    Q_INVOKABLE int getControlRangeLower(Sensors::ReadingType type) const;
    Q_INVOKABLE int getControlRangeUpper(Sensors::ReadingType type) const;

    QDate getVerificationDate() const { return m_verificationDate; }
    QString getModelDevice() const { return m_modelDevice; }
    QString getFwVersion() const { return m_fwVersion; }
    QString getSn() const { return m_serialNumber; }
    QDateTime getDateTime() const { return m_dateTime; }
    QByteArray getDeviceInfo() const { return m_deviceInfo; }
    int getMeasureInterval() const { return m_measureInterval; }
    int getStartDelay() const { return m_startDelay; }
    QVector<Data::LogPoint> getLogData() { return m_logs; }

    QString getLogStartTimeString();
    QString getLogEndTimeString();
    QString getLogDurationString();
    QString getLogCutStartTimeString();
    QString getLogCutEndTimeString();

    float getMinTemperature();
    float getMaxTemperature();
    float getMinHumidity();
    float getMaxHumidity();
    float getAverageHumidity();
    float getAverageWeightedHumidity();
    float getAverageTemperature();
    float getMedianTemperature();
    QString getViolationTimeString();
    QString getOvercoolingTimeString();
    QString getOverheatingTimeString();
    QString getNormTimeString();
    QString getMeasureIntervalString();
    QString getStartDelayString();
    QString getUnderHumidTimeString();
    QString getOverHumidTimeString();

    QString getLocation() const { return m_location; }
    QString getResponsible() const { return m_responsible; }
    QString getCompany() const { return m_companyName; }

    float getTemperature() const { return m_temperature; }
    float getHumid() const { return m_humidityIn; }
    uint8_t getVolumeLevel() const { return m_volumeLevel; }
    uint8_t getRangeValue() const { return m_rangeValue; }
    uint32_t getBlockSizeValue() const { return m_blockSizeValue; }
    QByteArray getDataBlock() const { return m_dataBlock; }
    std::array<bool, 9> getControlSettings() { return m_controlSettings; }
    uint8_t getControlFlags() const;
    bool getControlFlag(int index) const;
    void setControlFlag(int index, bool value);
    bool isInnerSensor() const { return m_isInnerSensor; }

    int getInnerTempLower() const;
    int getInnerTempUpper() const;
    int getOuterTempLower() const;
    int getOuterTempUpper() const;
    int getInnerHumidLower() const;
    int getInnerHumidUpper() const;
    int getOuterHumidLower() const;
    int getOuterHumidUpper() const;
    bool getControlStatus() const { return m_isControlled; }

    std::tuple<int8_t, int8_t, uint8_t, uint8_t, int8_t, int8_t, uint8_t, uint8_t> getRangeFor211();

    // Setters
    void setTemperature(float t);
    void setHumid(float h);
    void setVerificationDate(const QDate& d);
    void setModelDevice(const QString& deviceModel);
    void setFwVersion(const QString& fw);
    void setSn(const QString& sn);
    void setControlFlags(uint8_t flags);
    void setTimezone(int shift);
    void setDeviceInfo(const QByteArray& info);
    void setVolumeLevel(uint8_t level);
    void setBlockSizeValue(uint32_t size);
    void setDataBlock(const QByteArray& db);
    void setRangeValue(uint8_t range);
    void setControlSettings(std::array<bool, 9> array);
    void setControlStatus(bool status);
    void setSensorType211(bool isInner);

    // Методы для QML
    Q_INVOKABLE void setControlRangeLower(Sensors::ReadingType type, int limit);
    Q_INVOKABLE void setControlRangeUpper(Sensors::ReadingType type, int limit);
    Q_INVOKABLE void setDateTime(const QDateTime& dt);
    Q_INVOKABLE void setDateTime(const QString& dt);
    Q_INVOKABLE void setDate(const QString& date);
    Q_INVOKABLE void setTime(const QString& time);
    Q_INVOKABLE void setDateTimeNow();
    Q_INVOKABLE void setMeasureInterval(int minutes);
    Q_INVOKABLE void setStartDelay(int minutes);
    Q_INVOKABLE void setLogTimePeriod(long start, long end);
    Q_INVOKABLE void setLogDataRange(double from, double to);
    Q_INVOKABLE void setLocation(const QString& place);
    Q_INVOKABLE void setResponsible(const QString& name);
    Q_INVOKABLE void setCompany(const QString& company);

    void setInnerTempRange(int lower, int upper);
    void setOuterTempRange(int lower, int upper);
    void setInnerHumidRange(int lower, int upper);
    void setOuterHumidRange(int lower, int upper);
    void setRangeFor211(int8_t InTempLower, int8_t InTempUpper,
                        uint8_t InHumidLower, uint8_t InHumidUpper,
                        int8_t OutTempLower, int8_t OutTempUpper,
                        uint8_t OutHumidLower, uint8_t OutHumidUpper);

public slots:
    void setLogData(const QVector<Data::LogPoint>& data);
    Q_INVOKABLE void setControlRange(Sensors::ReadingType type, int min, int max);

protected:
    void decimateLogToSize(QVector<Data::LogPoint>& data);
    void cutLogData(QVector<Data::LogPoint>& data);

signals:
    void activeDeviceChanged(QString device);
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
    void logsStartTimeChanged(const QString& start);
    void logsEndTimeChanged(const QString& end);

private:
    void updateFilteredLogs();
    QString getDaysSuffix(int days);
    QString getHoursSuffix(int hours);
    QString getMinutesSuffix(int minutes);
    void dumpLogs(const QVector<Data::LogPoint>& data);

    std::unique_ptr<LogProcessor> m_processor;

    uint m_timezoneShift = 0;
    int m_measureInterval = 1;
    int m_startDelay = 15;
    long m_logStartTime = 0;
    long m_logEndTime = 0;
    double m_logDataStart = 0;
    double m_logDataEnd = 1;
    uint8_t m_controlFlags = 0;
    bool m_useInnerSensor = true;

    int m_temperatureControlLower = 0;
    int m_temperatureControlUpper = 0;

    QVector<Data::LogPoint> m_logs;
    QVector<Data::LogPoint> m_logsCut;
    QDate m_verificationDate;
    QString m_modelDevice;
    QString m_fwVersion;
    QString m_serialNumber;
    QString m_responsible;
    QString m_companyName;
    QString m_location;
    QDateTime m_dateTime;
    QByteArray m_deviceInfo;
    QMap<Sensors::ReadingType, std::pair<int, int>> m_currentRanges;

    float m_temperature = 0.0f;
    float m_humidityIn = 0.0f;
    uint8_t m_volumeLevel = 0;
    uint8_t m_rangeValue = 0;
    uint32_t m_blockSizeValue = 0;
    QByteArray m_dataBlock;
    std::array<bool, 9> m_controlSettings = { false };
    bool m_isInnerSensor = true;
    bool m_isControlled = true;

    int8_t m_inTempLower = 0;
    int8_t m_inTempUpper = 0;
    int8_t m_outTempLower = 0;
    int8_t m_outTempUpper = 0;
    uint8_t m_inHumidLower = 0;
    uint8_t m_inHumidUpper = 0;
    uint8_t m_outHumidLower = 0;
    uint8_t m_outHumidUpper = 0;
};

#endif // UNIFIEDINFOSTORAGE_H