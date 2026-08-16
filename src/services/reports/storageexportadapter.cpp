// storageexportadapter.cpp
#include "storageexportadapter.h"

StorageExportAdapter::StorageExportAdapter(UnifiedInfoStorage *storage, QObject *parent)
    : IExportDataProvider(parent), m_storage(storage)
{
    Q_ASSERT(m_storage);
}

QVector<Data::LogPoint> StorageExportAdapter::getLogData() const
{
    return m_storage->getLogData();
}

QString StorageExportAdapter::getSn() const { return m_storage->getSn(); }
QString StorageExportAdapter::getModelDevice() const { return m_storage->getModelDevice(); }
QString StorageExportAdapter::getCompany() const { return m_storage->getCompany(); }
QString StorageExportAdapter::getLocation() const { return m_storage->getLocation(); }
QString StorageExportAdapter::getResponsible() const { return m_storage->getResponsible(); }
QString StorageExportAdapter::getLogStartTimeString() const { return m_storage->getLogStartTimeString(); }
QString StorageExportAdapter::getLogEndTimeString() const { return m_storage->getLogEndTimeString(); }
QString StorageExportAdapter::getLogDurationString() const { return m_storage->getLogDurationString(); }
double StorageExportAdapter::getControlRangeLower(Sensors::ReadingType type) const { return m_storage->getControlRangeLower(type); }
double StorageExportAdapter::getControlRangeUpper(Sensors::ReadingType type) const { return m_storage->getControlRangeUpper(type); }
double StorageExportAdapter::getMaxTemperature() const { return m_storage->getMaxTemperature(); }
double StorageExportAdapter::getMinTemperature() const { return m_storage->getMinTemperature(); }
double StorageExportAdapter::getAverageTemperature() const { return m_storage->getAverageTemperature(); }
double StorageExportAdapter::getMedianTemperature() const { return m_storage->getMedianTemperature(); }
double StorageExportAdapter::getMaxHumidity() const { return m_storage->getMaxHumidity(); }
double StorageExportAdapter::getMinHumidity() const { return m_storage->getMinHumidity(); }
double StorageExportAdapter::getAverageHumidity() const { return m_storage->getAverageHumidity(); }
double StorageExportAdapter::getAverageWeightedHumidity() const { return m_storage->getAverageWeightedHumidity(); }
QString StorageExportAdapter::getNormTimeString() const { return m_storage->getNormTimeString(); }
QString StorageExportAdapter::getOvercoolingTimeString() const { return m_storage->getOvercoolingTimeString(); }
QString StorageExportAdapter::getOverheatingTimeString() const { return m_storage->getOverheatingTimeString(); }
QString StorageExportAdapter::getViolationTimeString() const { return m_storage->getViolationTimeString(); }
bool StorageExportAdapter::getIsCriticalViolation() const { return m_storage->getIsCriticalViolation(); }
int StorageExportAdapter::getTimezone() const { return m_storage->getTimezone(); }
int StorageExportAdapter::getMeasureInterval() const { return m_storage->getMeasureInterval(); }
int StorageExportAdapter::getStartDelay() const { return m_storage->getStartDelay(); }
QVector<Data::Inspection> StorageExportAdapter::getInspectionDateTimes() const { return m_storage->getInspectionDateTimes(); }