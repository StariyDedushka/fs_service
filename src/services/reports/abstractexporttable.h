#ifndef ABSTRACTEXPORTTABLE_H
#define ABSTRACTEXPORTTABLE_H

#include <QUrl>
#include <QLocale>
#include <QDesktopServices>
#include "logging.h"
#include <QDateTime>
#include <QtQml/QtQml>
#include "unifiedinfostorage.h"
#include "xlsxdocument.h"
#include <xlsxformat.h>


class AbstractExportTable: public QObject
{
    Q_OBJECT
    QML_INTERFACE
    QML_UNCREATABLE("This is an interface for table exporters")

public slots:
    virtual void generateTable() = 0;
    virtual void setTableSettings(uint timeStep, bool headersOnEachPage) = 0;

signals:
    void generated();
    void generationError();

private:
    virtual bool createFile() = 0;
    virtual void generateHeader() = 0;

};

#endif // ABSTRACTEXPORTTABLE_H