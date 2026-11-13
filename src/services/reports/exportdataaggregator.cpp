// exportdataaggregator.cpp
#include "exportdataaggregator.h"

ExportDataAggregator::ExportDataAggregator(DeviceStatus *deviceStatus,
                                           LogRepository *logRepository,
                                           ReportMetadata *reportMetadata,
                                           std::function<bool()> criticalViolationCheck,
                                           std::function<bool()> violationDataReadyCheck,
                                           QObject *parent)
    : IExportDataProvider(parent)
    , m_deviceStatus(deviceStatus)
    , m_logRepository(logRepository)
    , m_reportMetadata(reportMetadata)
    , m_criticalViolationCheck(std::move(criticalViolationCheck))
    , m_violationDataReadyCheck(std::move(violationDataReadyCheck))
{
    Q_ASSERT(m_deviceStatus);
    Q_ASSERT(m_logRepository);
    Q_ASSERT(m_reportMetadata);
}

// Deliberately the slider-cut data (LogRepository::m_logsCut), not the full log —
// only this report-generation-facing getter changed; ChartsPage.qml's own live
// on-screen chart reads LogRepository directly (via DataBridge), not through this
// interface, so its existing dynamic "cuts as you drag" behavior is untouched. The
// cut is whatever LogRepository::setLogDataRange() last set from the slider's
// current position -- captured fresh at the moment generateTable()/generatePdf()
// actually runs, not a separate snapshot mechanism.
QVector<Data::LogPoint> ExportDataAggregator::getLogData() const { return m_logRepository->getReportLogData(); }

qint64 ExportDataAggregator::getViolationMinutes() const
{
    return m_logRepository->getViolationMinutes();
}

// Chart-only sample: the on-screen/PDF chart stays at ~120 points for rendering
// speed and readable axis labels, while tables/journal/statistics use every point.
QVector<Data::LogPoint> ExportDataAggregator::getChartLogData() const { return m_logRepository->getFilteredLogData(); }

QString ExportDataAggregator::getSn() const { return m_deviceStatus->sn(); }
QString ExportDataAggregator::getModelDevice() const { return m_deviceStatus->modelDevice(); }
QString ExportDataAggregator::getCompany() const { return m_reportMetadata->company(); }
QString ExportDataAggregator::getLocation() const { return m_reportMetadata->location(); }
QString ExportDataAggregator::getResponsible() const { return m_reportMetadata->responsible(); }
QString ExportDataAggregator::getNextCalibrationDate() const
{
    // Reports must show the device's own verification (поверка) date, not a manually
    // typed one -- complaint R2, and the reference tool prints exactly this: the
    // device date plus 2 years as "Следующая поверка". The manual ReportMetadata
    // value remains only as a fallback for data that has no live device behind it
    // (SD-card sessions), where the date cannot be read at all.
    const QDate deviceDate = m_deviceStatus->verificationDate();
    if (deviceDate.isValid())
        return deviceDate.addYears(2).toString("dd.MM.yyyy");
    return m_reportMetadata->nextCalibrationDate();
}
bool ExportDataAggregator::getIsExternalSensor() const { return m_reportMetadata->isExternalSensor(); }
// The report's title/header period must describe the SAME window the charts, table and
// journal are built from -- i.e. the slider-cut range, not the full downloaded log.
// (Complaint R6: header said the full measurement period while the report itself was
// for the selected interval.) LogRepository's cut getters fall back to the full range
// when no cut has been applied (m_logDataStart/End default 0/1), so a full-range report
// is unchanged.
QString ExportDataAggregator::getLogStartTimeString() const { return m_logRepository->getLogCutStartTimeString(); }
QString ExportDataAggregator::getLogEndTimeString() const { return m_logRepository->getLogCutEndTimeString(); }
QString ExportDataAggregator::getLogDurationString() const { return m_logRepository->getLogDurationString(); }
double ExportDataAggregator::getControlRangeLower(Sensors::ReadingType type) const { return m_deviceStatus->getControlRangeLower(type); }
double ExportDataAggregator::getControlRangeUpper(Sensors::ReadingType type) const { return m_deviceStatus->getControlRangeUpper(type); }
double ExportDataAggregator::getMaxTemperature(bool external) const { return m_logRepository->getMaxTemperature(external); }
double ExportDataAggregator::getMinTemperature(bool external) const { return m_logRepository->getMinTemperature(external); }
double ExportDataAggregator::getAverageTemperature(bool external) const { return m_logRepository->getAverageTemperature(external); }
double ExportDataAggregator::getMedianTemperature(bool external) const { return m_logRepository->getMedianTemperature(external); }
double ExportDataAggregator::getMaxHumidity(bool external) const { return m_logRepository->getMaxHumidity(external); }
double ExportDataAggregator::getMinHumidity(bool external) const { return m_logRepository->getMinHumidity(external); }
double ExportDataAggregator::getAverageHumidity(bool external) const { return m_logRepository->getAverageHumidity(external); }
double ExportDataAggregator::getAverageWeightedHumidity(bool external) const { return m_logRepository->getAverageWeightedHumidity(external); }
QString ExportDataAggregator::getNormTimeString() const { return m_logRepository->getNormTimeString(); }
QString ExportDataAggregator::getOvercoolingTimeString() const { return m_logRepository->getOvercoolingTimeString(); }
QString ExportDataAggregator::getOverheatingTimeString() const { return m_logRepository->getOverheatingTimeString(); }
QString ExportDataAggregator::getViolationTimeString() const { return m_logRepository->getViolationTimeString(); }
QString ExportDataAggregator::getUnderHumidTimeString() const { return m_logRepository->getUnderHumidTimeString(); }
QString ExportDataAggregator::getOverHumidTimeString() const { return m_logRepository->getOverHumidTimeString(); }
int ExportDataAggregator::getTimezone() const { return static_cast<int>(m_deviceStatus->timezoneShift()); }
int ExportDataAggregator::getMeasureInterval() const { return m_deviceStatus->measureInterval(); }
int ExportDataAggregator::getStartDelay() const { return m_deviceStatus->startDelay(); }
QVector<Data::Inspection> ExportDataAggregator::getInspectionDateTimes() const { return m_logRepository->getInspectionDateTimes(); }
