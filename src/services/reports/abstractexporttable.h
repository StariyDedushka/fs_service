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

signals:
    void generated();
    void generationError();

protected:
    IExportDataProvider *m_dataProvider = nullptr;
};

#endif