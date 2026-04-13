// unifiedinfostorage.h
#ifndef UNIFIEDINFOSTORAGE_H
#define UNIFIEDINFOSTORAGE_H

#include "abstractinfostorage.h"
#include "abstractlogprocessor.h"
#include <memory>

class UnifiedInfoStorage : public AbstractInfoStorage
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(uint timezoneShift READ getTimezone WRITE setTimezone NOTIFY timezoneChanged)
    Q_PROPERTY(QDateTime dateTime READ getDateTime WRITE setDateTime NOTIFY dateTimeChanged)

public:
    UnifiedInfoStorage();
    explicit UnifiedInfoStorage(std::unique_ptr<AbstractLogProcessor> processor);
    ~UnifiedInfoStorage() override = default;

    // Управление процессором логов (Bridge)
    void setLogProcessor(std::unique_ptr<AbstractLogProcessor> processor);
    AbstractLogProcessor* logProcessor() const { return m_processor.get(); }

    // Getters (полностью совместимые с AbstractInfoStorage)
    Q_INVOKABLE uint getTimezone() const override { return m_timezoneShift; }
    Q_INVOKABLE int getControlRangeLower(const QString& field) const override;
    Q_INVOKABLE int getControlRangeUpper(const QString& field) const override;
    QDate getVerificationDate() const override { return m_verificationDate; }
    Q_INVOKABLE QString getModelDevice() const override { return m_modelDevice; }
    Q_INVOKABLE QString getFwVersion() const override { return m_fwVersion; }
    Q_INVOKABLE QString getSn() const override { return m_serialNumber; }
    Q_INVOKABLE QDateTime getDateTime() const override { return m_dateTime; }
    Q_INVOKABLE QByteArray getDeviceInfo() const override { return m_deviceInfo; }
    Q_INVOKABLE int getMeasureInterval() const override { return m_measureInterval; }
    Q_INVOKABLE int getStartDelay() const override { return m_startDelay; }
    QVector<Data::LogPoint> getLogData() override { return m_logsFiltered; }
    Q_INVOKABLE long getLogStartTime() override { return m_logStartTime; }
    Q_INVOKABLE long getLogEndTime() override { return m_logEndTime; }
    QString getLocation() const override { return m_location; }
    QString getResponsible() const override { return m_responsible; }
    QString getCompany() const override { return m_companyName; }

    // Специфичные для 1xx методы (для обратной совместимости с InfoStorage1xx)
    float getTemperature() const { return m_temperature; }
    float getHumid() const { return m_humidity; }
    uint8_t getVolumeLevel() const { return m_volumeLevel; }
    uint8_t getRangeValue() const { return m_rangeValue; }
    uint32_t getBlockSizeValue() const { return m_blockSizeValue; }
    QByteArray getDataBlock() const { return m_dataBlock; }
    bool* getControlSettings() { return m_controlSettings; }
    bool isInnerSensor() const { return m_isInnerSensor; }

    std::tuple<int8_t, int8_t, uint8_t, uint8_t, int8_t, int8_t, uint8_t, uint8_t> getRangeFor211();

    // Setters (полностью совместимые)
    void setTemperature(float t) override;
    void setHumid(float h);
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
    Q_INVOKABLE void setMeasureInterval(int minutes) override;
    Q_INVOKABLE void setStartDelay(int minutes) override;
    Q_INVOKABLE void setLogTimePeriod(long start, long end) override;
    Q_INVOKABLE void setLogDataRange(double from, double to) override;
    Q_INVOKABLE void setLocation(const QString& place) override;
    Q_INVOKABLE void setResponsible(const QString& name) override;
    Q_INVOKABLE void setCompany(const QString& company) override;
    void setTimezone(int shift) override;

    // Специфичные для 1xx сеттеры
    void setDeviceInfo(const QByteArray& info);
    void setVolumeLevel(uint8_t level);
    void setBlockSizeValue(uint32_t size);
    void setDataBlock(const QByteArray& db);
    void setRangeValue(uint8_t range);
    void setControlSettings(bool* array);
    void setRangeFor211(int8_t InTempLower, int8_t InTempUpper,
                        uint8_t InHumidLower, uint8_t InHumidUpper,
                        int8_t OutTempLower, int8_t OutTempUpper,
                        uint8_t OutHumidLower, uint8_t OutHumidUpper);
    void setSensorType211(bool isInner);

public slots:
    void setLogData(const QVector<Data::LogPoint>& data) override;
    Q_INVOKABLE void setControlRange(const QString& field, int min, int max) override;

protected:
    void filterLogRecords(QVector<Data::LogPoint>& data) override;
    void decimateLogToSize(QVector<Data::LogPoint>& data) override;
    void cutLogData(QVector<Data::LogPoint>& data) override;

signals:
    void activeDeviceChanged(QString device);

private:
    void updateFilteredLogs();
    void autoSelectProcessor();

    // Bridge: процессор логов
    std::unique_ptr<AbstractLogProcessor> m_processor;

    // Общие поля (как в Si3kInfoStorage)
    uint m_timezoneShift = 0;
    int m_measureInterval = 1;
    int m_startDelay = 15;
    long m_logStartTime = 0;
    long m_logEndTime = 0;
    double m_logDataStart = 0;
    double m_logDataEnd = 1;

    QVector<Data::LogPoint> m_logs;
    QVector<Data::LogPoint> m_logsFiltered;
    QDate m_verificationDate;
    QString m_modelDevice;
    QString m_fwVersion;
    QString m_serialNumber;
    QString m_responsible;
    QString m_companyName;
    QString m_location;
    QDateTime m_dateTime;
    QByteArray m_deviceInfo;
    QMap<QString, std::pair<int, int>> m_currentRanges;

    float m_temperature = 0.0f;
    float m_humidity = 0.0f;
    uint8_t m_volumeLevel = 0;
    uint8_t m_rangeValue = 0;
    uint32_t m_blockSizeValue = 0;
    QByteArray m_dataBlock;
    bool m_controlSettings[9] = {false};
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