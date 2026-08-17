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
    // Q_PROPERTY(QDateTime InspectionDate READ getInspectionDateTimes /*WRITE setInspectionDate*/ NOTIFY inspectionDatesChanged)
    Q_PROPERTY(Device::DeviceState deviceState READ getDeviceState NOTIFY deviceStateChanged)
    Q_PROPERTY(uint8_t presetIndex READ getPresetIndex WRITE setTableIntervalsDataIndex NOTIFY presetIndexChanged)

    // Свойства измерений
    Q_PROPERTY(int measureInterval READ getMeasureInterval WRITE setMeasureInterval NOTIFY intervalChanged)
    Q_PROPERTY(int startDelay READ getStartDelay WRITE setStartDelay NOTIFY startDelayChanged)
    // Q_PROPERTY(float measurement READ getMeasurement WRITE setMeasurement)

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
    Q_PROPERTY(bool isInnerSensor READ isInnerSensor NOTIFY sensorChanged)

    // Свойства лог-данных
    Q_PROPERTY(QVector<Data::LogPoint> logData READ getLogData NOTIFY logsDataChanged)

public:
    UnifiedInfoStorage();
    explicit UnifiedInfoStorage(QObject* parent = nullptr);
    ~UnifiedInfoStorage() = default;

    void setLogProcessor(std::unique_ptr<LogProcessor> processor);
    LogProcessor* logProcessor() const { return m_processor.get(); }

    // Getters
    uint getTimezone() const { return m_timezoneShift; }

    Q_INVOKABLE int getControlRangeLower(Sensors::ReadingType type) const;
    Q_INVOKABLE int getControlRangeUpper(Sensors::ReadingType type) const;

    QVector<Data::Inspection> getInspectionDateTimes() const { return m_inspectionDates; }
    QString getModelDevice() const { return m_modelDevice; }
    QString getFwVersion() const { return m_fwVersion; }
    QString getSn() const { return m_serialNumber; }
    QDateTime getDateTime() const { return m_dateTime; }
    Device::DeviceState getDeviceState() const { return m_deviceState; }
    // Device::DeviceState getDevicePrevState() const { return m_devicePrevState; }
    int getMeasureInterval() const { return m_measureInterval; }
    int getStartDelay() const { return m_startDelay; }
    QVector<Data::LogPoint> getLogData() { return m_logs; }
    // QVector<Data::LogPoint> getThinnedByTime(int timeStep = 1) const;

    // methods for real time checks
    Q_INVOKABLE bool checkForViolation() const;

    QString getLogStartTimeString();
    QString getLogEndTimeString();
    QString getLogDurationString();
    QString getLogCutStartTimeString();
    QString getLogCutEndTimeString();

    Q_INVOKABLE long getLogsStartTime() { return m_logStartTime; }
    Q_INVOKABLE long getLogsEndTime() { return m_logEndTime; }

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

    int getIntervalViolationTime(int index, int row) const;
    int getIntervalViolationTimeTotal(int index, int row) const;

    bool getIsCriticalViolation() const { return m_criticalViolation; }

    QString getLocation() const { return m_location; }
    QString getResponsible() const { return m_responsible; }
    QString getCompany() const { return m_companyName; }

    Q_INVOKABLE float getMeasurement(Sensors::ReadingType type) const;
    Q_INVOKABLE void setMeasurement(Sensors::ReadingType type, float value);


    uint8_t getVolumeLevel() const { return m_volumeLevel; }
    uint8_t getRangeValue() const { return m_rangeValue; }
    QVector<TableIntervals::RangeTableEntry> getPreset() { return m_currentPreset; }
    uint8_t getPresetIndex() { return m_currentPresetIndex; }
    uint32_t getBlockSizeValue() const { return m_blockSizeValue; }
    std::array<bool, 9> getControlSettings() { return m_controlSettings; }
    uint8_t getControlFlags() const;
    bool getControlFlag(int index) const;
    void setControlFlag(int index, bool value);
    bool isInnerSensor() const { return m_isInnerSensor; }

    bool getControlStatus() const { return m_isControlled; }


    // Setters
    void setTemperature(Sensors::ReadingType type, float t);
    void setHumid(Sensors::ReadingType type, float h);
    void addInspectionDateTime(long start, long end);
    void setModelDevice(const QString& deviceModel);
    void setFwVersion(const QString& fw);
    void setSn(const QString& sn);
    void setControlFlags(uint8_t flags);
    void setTimezone(int shift);
    void setDeviceInfo(const QByteArray& info);
    void setVolumeLevel(uint8_t level);
    void setBlockSizeValue(uint32_t size);
    void setRangeValue(uint8_t range);
    void setControlSettings(std::array<bool, 9> array);
    void setControlStatus(bool status);
    void setSensorType211(bool isInner);
    void setDeviceState(Device::DeviceState state, Device::DeviceState prevState);
    // void setDevicePrevState(Device::DeviceState prestate);

    // Методы для QML
    Q_INVOKABLE void setControlRangeLower(Sensors::ReadingType type, int limit);
    Q_INVOKABLE void setControlRangeUpper(Sensors::ReadingType type, int limit);
    Q_INVOKABLE void setDateTime(const QDateTime& dt);
    Q_INVOKABLE void setDateTimeFromString(const QString& dt);
    Q_INVOKABLE void setInspectionDateFromString(const QString& date);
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
    Q_INVOKABLE void setTableIntervalsDataIndex(int index);

    // void setInnerTempRange(int lower, int upper);
    // void setOuterTempRange(int lower, int upper);
    // void setInnerHumidRange(int lower, int upper);
    // void setOuterHumidRange(int lower, int upper);

public slots:
    void setLogData(const QVector<Data::LogPoint>& data);
    Q_INVOKABLE void setControlRange(Sensors::ReadingType type, int min, int max);
    void setViolationsTable(const QVector<TableViolations::ViolationCounters>& data);
    void setTableIntervalsData(const QVector<TableIntervals::RangeTableEntry>& preset);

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
    void measurementChanged();
    void sensorChanged();
    void deviceStateChanged();
    void devicePrevStateChanged();
    void presetIndexChanged(int index);
    void tableIntervalsDataModelChanged(const QVector<TableIntervals::RangeTableEntry>& data);
    void violationsDataChanged(const QVector<TableViolations::ViolationCounters>& data);
    void inspectionDatesChanged(QVector<Data::Inspection> inspections);
    void criticalViolationFound();

private:
    void updateFilteredLogs();
    QString getDaysSuffix(int days);
    QString getHoursSuffix(int hours);
    QString getMinutesSuffix(int minutes);
    void dumpLogs(const QVector<Data::LogPoint>& data);

    void checkForExceedingViolations(const QVector<TableViolations::ViolationCounters> &table);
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

    int totalIntervalViolationTime = 0;

    int m_temperatureControlLower = 0;
    int m_temperatureControlUpper = 0;

    QVector<Data::LogPoint> m_logs;
    QVector<Data::LogPoint> m_logsCut;
    QVector<Data::Inspection> m_inspectionDates;
    QString m_modelDevice;
    QString m_fwVersion;
    QString m_serialNumber;
    QString m_responsible;
    QString m_companyName;
    QString m_location;
    QDateTime m_dateTime;
    QMap<Sensors::ReadingType, std::pair<int, int>> m_currentRanges;
    int m_currentPresetIndex = 0;
    QVector<TableIntervals::RangeTableEntry> m_currentPreset;
    QVector<TableViolations::ViolationCounters> m_currentViolations;
    Device::DeviceState m_deviceState = Device::NOP;
    Device::DeviceState m_devicePrevState = Device::NOP;

    uint8_t m_volumeLevel = 0;
    uint8_t m_rangeValue = 0;
    uint32_t m_blockSizeValue = 0;
    std::array<bool, 9> m_controlSettings = { false };
    bool m_isInnerSensor = true;
    bool m_isControlled = true;
    bool m_criticalViolation = false;

    float m_inTemp= 0;
    float m_outTemp= 0;
    uint8_t m_inHumid = 0;
    uint8_t m_outHumid = 0;
};

#endif // UNIFIEDINFOSTORAGE_H