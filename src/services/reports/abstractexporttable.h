// abstractexporttable.h
#ifndef ABSTRACTEXPORTTABLE_H
#define ABSTRACTEXPORTTABLE_H

#include <QObject>
#include <QtQml/QtQml>
#include "logging.h"
#include "xlsxdocument.h"
#include "xlsxformat.h"
#include "iexportdataprovider.h"

class AbstractExportTable : public QObject
{
    Q_OBJECT
    QML_INTERFACE
    QML_UNCREATABLE("Interface for table exporters")

public:
    explicit AbstractExportTable(IExportDataProvider *dataProvider, QObject *parent = nullptr)
        : QObject(parent), m_dataProvider(dataProvider) {}
    virtual ~AbstractExportTable() = default;

public slots:
    virtual void generateTable() = 0;
    virtual void setTableSettings(uint timeStep, bool headersOnEachPage) {
        Q_UNUSED(timeStep)
        Q_UNUSED(headersOnEachPage)
    }
    // Called by ExportManager before generateTable(), once it has computed the
    // descriptive <модель>_<серийный номер>_<от>_<до>.xlsx path. Each exporter's own
    // hardcoded default (e.g. "temperature_report_212.xlsx" in the CWD) is only ever
    // used as a fallback if this is never called (e.g. a test driving the exporter
    // directly).
    virtual void setOutputPath(const QString &path) = 0;

signals:
    void generated();
    void generationError();

protected:
    IExportDataProvider *m_dataProvider = nullptr;
};

#endif