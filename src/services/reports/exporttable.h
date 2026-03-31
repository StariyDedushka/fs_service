#ifndef ExportTable_H
#define ExportTable_H

#include <QUrl>
#include <QDate>
#include <QDebug>
#include <QLocale>
#include <QDesktopServices>
#include "logging.h"
#include "abstractinfostorage.h"
#include <QDateTime>
#include "xlsxdocument.h"
#include <xlsxformat.h>


class ExportTable: public QObject
{
    Q_OBJECT

public:
    ExportTable(AbstractInfoStorage *storage = nullptr, QObject *parent = nullptr);


public slots:
    Q_INVOKABLE void generateTable();
    void onStorageChanged(AbstractInfoStorage *storage);


private:
    bool createFile();
    QString padText(const QString& text, int minLength);
    QString m_defaultPath = "si3k_table.xlsx";
    AbstractInfoStorage *m_storage;
    QXlsx::Document m_xlsx;

};

#endif // ExportTable_H
