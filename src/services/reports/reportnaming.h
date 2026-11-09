// reportnaming.h
#ifndef REPORTNAMING_H
#define REPORTNAMING_H

#include <QString>

// Pure file-name construction for generated reports, split out of ExportManager so
// the customer-facing naming rules (model_serial_from_to[_in|_out].ext) can be
// unit-tested without a PDF/QXlsx pipeline.
namespace ReportNaming {
QString buildFileName(const QString &modelName,
                      const QString &serialNumber,
                      const QString &startDate,
                      const QString &endDate,
                      const QString &extension,
                      const QString &sensorSuffix = QString());
}

#endif // REPORTNAMING_H
