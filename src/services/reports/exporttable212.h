#ifndef EXPORTTABLE212_H
#define EXPORTTABLE212_H

#include "abstractexporttable.h"


class ExportTable212: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTable212(UnifiedInfoStorage *storage);
    // void toPDF() override;


public slots:
    Q_INVOKABLE void generateTable() override;


private:
    bool createFile() override;
    QString m_defaultPath = "table_212.xlsx";
    UnifiedInfoStorage *m_storage;
    QXlsx::Document m_xlsx;
};

#endif // ExportTable_H
