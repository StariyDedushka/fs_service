// unifiedinfostorage.h
#ifndef UNIFIEDINFOSTORAGE_H
#define UNIFIEDINFOSTORAGE_H

//
#include "abstractlogprocessor.h"
#include <memory>
#include "logging.h"
#include <QtQml/QtQml>
#include "logprocessor.h"
#include "data_structures.h"
// #include "../reports/abstractpdfexporter.h"

class UnifiedInfoStorage : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(uint timezoneShift READ getTimezone WRITE setTimezone NOTIFY timezoneChanged)
    // Q_PROPERTY(QString dateTime READ getDateTime WRITE setDateTime NOTIFY dateTimeChanged)
    Q_PROPERTY(QString logStartTime READ getLogCutStartTimeString NOTIFY logsStartTimeChanged)
    Q_PROPERTY(QString logEndTime READ getLogCutEndTimeString NOTIFY logsEndTimeChanged)

public:
    UnifiedInfoStorage();
    explicit UnifiedInfoStorage(std::unique_ptr<LogProcessor> processor);
    ~UnifiedInfoStorage() = default;

    // Управление процессором логов (Bridge)
    void setLogProcessor(std::unique_ptr<LogProcessor> processor);
    LogProcessor* logProcessor() const { return m_processor.get(); }

    // Getters (полностью совместимые с UnifiedInfoStorage)
    Q_INVOKABLE uint getTimezone() const { return m_timezoneShift; }
    Q_INVOKABLE int getControlRangeLower(Sensors::ReadingType type) const;
    Q_INVOKABLE int getControlRangeUpper(Sensors::ReadingType type) const;
    QDate getVerificationDate() const { return m_verificationDate; }
    Q_INVOKABLE QString getModelDevice() const { return m_modelDevice; }
    Q_INVOKABLE QString getFwVersion() const { return m_fwVersion; }
    Q_INVOKABLE QString getSn() const { return m_serialNumber; }
    Q_INVOKABLE QDateTime getDateTime() const { return m_dateTime; }
    Q_INVOKABLE QByteArray getDeviceInfo() const { return m_deviceInfo; }
    Q_INVOKABLE int getMeasureInterval() const { return m_measureInterval; }
    Q_INVOKABLE int getStartDelay() const { return m_startDelay; }
    QVector<Data::LogPoint> getLogData() { return m_logs; }
    Q_INVOKABLE QString getLogStartTimeString();
    Q_INVOKABLE QString getLogEndTimeString();
    Q_INVOKABLE QString getLogDurationString();
    Q_INVOKABLE QString getLogCutStartTimeString();
    Q_INVOKABLE QString getLogCutEndTimeString();

    float getMinTemperature();
    float getMaxTemperature();
    float getAverageTemperature();
    float getMedianTemperature();
    QString getViolationTimeString();
    QString getOvercoolingTimeString();
    QString getOverheatingTimeString();
    QString getNormTimeString();
    QString getMeasureIntervalString();
    QString getStartDelayString();

    QString getLocation() const { return m_location; }
    QString getResponsible() const { return m_responsible; }
    QString getCompany() const { return m_companyName; }

    // Специфичные для 1xx методы (для обратной совместимости с InfoStorage1xx)
    float getTemperature() const { return m_temperature; }
    float getHumid() const { return m_humidity; }
    uint8_t getVolumeLevel() const { return m_volumeLevel; }
    uint8_t getRangeValue() const { return m_rangeValue; }
    uint32_t getBlockSizeValue() const { return m_blockSizeValue; }
    QByteArray getDataBlock() const { return m_dataBlock; }
    std::array<bool, 9> getControlSettings() { return m_controlSettings; }
    uint8_t getControlFlags() const;
    bool getControlFlag(int index) const;
    void setControlFlag(int index, bool value);
    bool isInnerSensor() const { return m_isInnerSensor; }

    // ==================== CONTROL RANGES 8 (для 2xx) ====================
    void setInnerTempRange(int lower, int upper);
    int getInnerTempLower() const;
    int getInnerTempUpper() const;

    void setOuterTempRange(int lower, int upper);
    int getOuterTempLower() const;
    int getOuterTempUpper() const;

    void setInnerHumidRange(int lower, int upper);
    int getInnerHumidLower() const;
    int getInnerHumidUpper() const;

    void setOuterHumidRange(int lower, int upper);
    int getOuterHumidLower() const;
    int getOuterHumidUpper() const;

    std::tuple<int8_t, int8_t, uint8_t, uint8_t, int8_t, int8_t, uint8_t, uint8_t> getRangeFor211();

    // Setters (полностью совместимые)
    void setTemperature(float t);
    void setHumid(float h);
    void setVerificationDate(const QDate& d);
    void setModelDevice(const QString& deviceModel);
    void setFwVersion(const QString& fw);
    void setSn(const QString& sn);
    void setControlFlags(uint8_t flags);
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
    void setTimezone(int shift);

    // Специфичные для 1xx сеттеры
    void setDeviceInfo(const QByteArray& info);
    void setVolumeLevel(uint8_t level);
    void setBlockSizeValue(uint32_t size);
    void setDataBlock(const QByteArray& db);
    void setRangeValue(uint8_t range);
    void setControlSettings(std::array<bool, 9> array);
    void setRangeFor211(int8_t InTempLower, int8_t InTempUpper,
                        uint8_t InHumidLower, uint8_t InHumidUpper,
                        int8_t OutTempLower, int8_t OutTempUpper,
                        uint8_t OutHumidLower, uint8_t OutHumidUpper);
    void setSensorType211(bool isInner);

public slots:
    void setLogData(const QVector<Data::LogPoint>& data);
    Q_INVOKABLE void setControlRange(Sensors::ReadingType type, int min, int max);

protected:
    // void filterLogRecords(QVector<Data::LogPoint>& data);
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

    // Bridge: процессор логов
    std::unique_ptr<LogProcessor> m_processor;
    // AbstractPdfExporter *m_exporter;

    // Общие поля (как в Si3kInfoStorage)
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

    int m_innerTempLower = 0;
    int m_innerTempUpper = 0;
    int m_outerTempLower = 0;
    int m_outerTempUpper = 0;
    int m_innerHumidLower = 0;
    int m_innerHumidUpper = 0;
    int m_outerHumidLower = 0;
    int m_outerHumidUpper = 0;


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
    float m_humidity = 0.0f;
    uint8_t m_volumeLevel = 0;
    uint8_t m_rangeValue = 0;
    uint32_t m_blockSizeValue = 0;
    QByteArray m_dataBlock;
    std::array<bool, 9> m_controlSettings = { false };
    bool m_isInnerSensor = true;

    // Диапазоны для 211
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