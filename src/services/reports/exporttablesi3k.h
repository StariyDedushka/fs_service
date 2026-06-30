#ifndef EXPORTTABLESI3K_H
#define EXPORTTABLESI3K_H

#include "abstractexporttable.h"


class ExportTableSi3k: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTableSi3k(UnifiedInfoStorage *storage);
    // void toPDF() override;


public slots:
    Q_INVOKABLE void generateTable() override;


private:
    bool createFile() override;
    QString m_defaultPath = "table_si3k.xlsx";
    UnifiedInfoStorage *m_storage;
    QXlsx::Document m_xlsx;
};

#endif // ExportTable_H
