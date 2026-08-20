// exportdataaggregator.cpp
#include "exportdataaggregator.h"

ExportDataAggregator::ExportDataAggregator(DeviceStatus *deviceStatus,
                                           LogRepository *logRepository,
                                           ReportMetadata *reportMetadata,
                                           QObject *parent)
    : IExportDataProvider(parent)
    , m_deviceStatus(deviceStatus)
    , m_logRepository(logRepository)
    , m_reportMetadata(reportMetadata)
{
    Q_ASSERT(m_deviceStatus);
    Q_ASSERT(m_logRepository);
    Q_ASSERT(m_reportMetadata);
}

QVector<Data::LogPoint> ExportDataAggregator::getLogData() const { return m_logRepository->getLogData(); }

QString ExportDataAggregator::getSn() const { return m_deviceStatus->sn(); }
QString ExportDataAggregator::getModelDevice() const { return m_deviceStatus->modelDevice(); }
QString ExportDataAggregator::getCompany() const { return m_reportMetadata->company(); }
QString ExportDataAggregator::getLocation() const { return m_reportMetadata->location(); }
QString ExportDataAggregator::getResponsible() const { return m_reportMetadata->responsible(); }
QString ExportDataAggregator::getNextCalibrationDate() const { return m_reportMetadata->nextCalibrationDate(); }
bool ExportDataAggregator::getIsExternalSensor() const { return m_reportMetadata->isExternalSensor(); }
QString ExportDataAggregator::getLogStartTimeString() const { return m_logRepository->getLogStartTimeString(); }
QString ExportDataAggregator::getLogEndTimeString() const { return m_logRepository->getLogEndTimeString(); }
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
