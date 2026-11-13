#ifndef EXPORTDATAAGGREGATOR_H
#define EXPORTDATAAGGREGATOR_H

#include "iexportdataprovider.h"
#include "devicestatus.h"
#include "logrepository.h"
#include "reportmetadata.h"
#include <QObject>
#include <functional>

/**
 * @brief Composes three small, focused sources into the single IExportDataProvider
 * interface the exporter classes (ExportTable102/212/Si3k, PdfExporter102/212/Si3k)
 * depend on: DeviceStatus (device identity/state/control ranges/timing), LogRepository
 * (log data + statistics + violation-time strings), and ReportMetadata (company/
 * location/responsible — originally meant to reuse Settings, which already had orphaned
 * properties for exactly this, but Settings lives in `core` and `reports` cannot depend
 * on `core` without a circular dependency — see reportmetadata.h).
 *
 * Every method here is a one-line delegation — there is no transformation left to do,
 * now that the three sources are each already shaped like IExportDataProvider expects.
 * Named "adapter" until UnifiedInfoStorage was deleted (it used to bridge that class's
 * different method shapes); kept as a class because splitting IExportDataProvider into
 * three smaller interfaces would mean every exporter takes three constructor
 * parameters instead of one, for no behavioral gain.
 */
class ExportDataAggregator : public IExportDataProvider
{
    Q_OBJECT
public:
    // criticalViolationCheck is type-erased (not a TableModelViolations* directly)
    // specifically so this header/library doesn't need to depend on `core`, where
    // TableModelViolations/TableModelIntervals live -- same constraint that shaped
    // ReportMetadata's design (see its own doc comment). ApplicationContext (which
    // legitimately sees both `core` and `reports`) supplies the actual callable.
    explicit ExportDataAggregator(DeviceStatus *deviceStatus,
                                  LogRepository *logRepository,
                                  ReportMetadata *reportMetadata,
                                  std::function<bool()> criticalViolationCheck = {},
                                  std::function<bool()> violationDataReadyCheck = {},
                                  QObject *parent = nullptr);

    // IExportDataProvider
    QVector<Data::LogPoint> getLogData() const override;
    QVector<Data::LogPoint> getChartLogData() const override;
    QString getSn() const override;
    QString getModelDevice() const override;
    QString getCompany() const override;
    QString getLocation() const override;
    QString getResponsible() const override;
    QString getNextCalibrationDate() const override;
    bool getIsExternalSensor() const override;
    QString getLogStartTimeString() const override;
    QString getLogEndTimeString() const override;
    QString getLogDurationString() const override;
    double getControlRangeLower(Sensors::ReadingType type) const override;
    double getControlRangeUpper(Sensors::ReadingType type) const override;
    double getMaxTemperature(bool external = false) const override;
    double getMinTemperature(bool external = false) const override;
    double getAverageTemperature(bool external = false) const override;
    double getMedianTemperature(bool external = false) const override;
    double getMaxHumidity(bool external = false) const override;
    double getMinHumidity(bool external = false) const override;
    double getAverageHumidity(bool external = false) const override;
    double getAverageWeightedHumidity(bool external = false) const override;
    QString getNormTimeString() const override;
    QString getOvercoolingTimeString() const override;
    QString getOverheatingTimeString() const override;
    QString getViolationTimeString() const override;
    QString getUnderHumidTimeString() const override;
    QString getOverHumidTimeString() const override;
    // Delegates to TableModelViolations::hasCriticalViolation() via the injected
    // callback (see constructor) -- si3k-only in practice, since that's the only
    // model with a configured allowedDuration/isCumulative tolerance table; returns
    // false (matches the old, always-false behavior) if no callback was supplied.
    bool getIsCriticalViolation() const override { return m_criticalViolationCheck ? m_criticalViolationCheck() : false; }
    bool getViolationDataReady() const override { return m_violationDataReadyCheck ? m_violationDataReadyCheck() : true; }
    qint64 getViolationMinutes() const override;
    int getTimezone() const override;
    int getMeasureInterval() const override;
    int getStartDelay() const override;
    QVector<Data::Inspection> getInspectionDateTimes() const override;

private:
    DeviceStatus *m_deviceStatus;
    LogRepository *m_logRepository;
    ReportMetadata *m_reportMetadata;
    std::function<bool()> m_criticalViolationCheck;
    std::function<bool()> m_violationDataReadyCheck;
};

#endif // EXPORTDATAAGGREGATOR_H
