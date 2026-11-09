// reportnaming.cpp
#include "reportnaming.h"

QString ReportNaming::buildFileName(const QString &modelName,
                                    const QString &serialNumber,
                                    const QString &startDate,
                                    const QString &endDate,
                                    const QString &extension,
                                    const QString &sensorSuffix)
{
    return modelName + "_" + serialNumber + "_" + startDate + "_" + endDate
           + sensorSuffix + "." + extension;
}
