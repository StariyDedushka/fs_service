#ifndef EXPORTTABLESI3K_H
#define EXPORTTABLESI3K_H

#include "abstractexporttable.h"


class ExportTableSi3k: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTableSi3k(UnifiedInfoStorage *storage = nullptr);


public slots:
    Q_INVOKABLE void generateTable() override;
    void onStorageChanged(UnifiedInfoStorage *storage) override;


private:
    bool createFile() override;
    QString m_defaultPath = "si3k_table.xlsx";
    UnifiedInfoStorage *m_storage;
    QXlsx::Document m_xlsx;
};

#endif // ExportTable_H
