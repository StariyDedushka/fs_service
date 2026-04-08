#ifndef ABSTRACTEXPORTTABLE_H
#define ABSTRACTEXPORTTABLE_H

#include <QUrl>
#include <QLocale>
#include <QDesktopServices>
#include "logging.h"
#include "abstractinfostorage.h"
#include <QDateTime>
#include "xlsxdocument.h"
#include <xlsxformat.h>


class AbstractExportTable: public QObject
{
    Q_OBJECT
    QML_INTERFACE
    QML_UNCREATABLE("This is an interface for table exporters")

public slots:
    virtual void generateTable() = 0;
    virtual void onStorageChanged(AbstractInfoStorage *storage) = 0;

signals:
    void tableGenerated();
    void generationError();

private:
    virtual bool createFile() = 0;

};

#endif // ABSTRACTEXPORTTABLE_H