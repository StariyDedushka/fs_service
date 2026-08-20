#ifndef EXPORTDATAAGGREGATOR_H
#define EXPORTDATAAGGREGATOR_H

#include "iexportdataprovider.h"
#include "devicestatus.h"
#include "logrepository.h"
#include "reportmetadata.h"
#include <QObject>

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
    explicit ExportDataAggregator(DeviceStatus *deviceStatus,
                                  LogRepository *logRepository,
                                  ReportMetadata *reportMetadata,
                                  QObject *parent = nullptr);

    // IExportDataProvider
    QVector<Data::LogPoint> getLogData() const override;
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
    // UnifiedInfoStorage::checkForExceedingViolations() (the only thing that could ever
    // set this flag) was confirmed dead — never called from anywhere, so this was
    // already unconditionally false in practice. Hardcoded here rather than carried
    // forward as a never-set field — same observable result, no dead state to migrate.
    bool getIsCriticalViolation() const override { return false; }
    int getTimezone() const override;
    int getMeasureInterval() const override;
    int getStartDelay() const override;
    QVector<Data::Inspection> getInspectionDateTimes() const override;

private:
    DeviceStatus *m_deviceStatus;
    LogRepository *m_logRepository;
    ReportMetadata *m_reportMetadata;
};

#endif // EXPORTDATAAGGREGATOR_H
