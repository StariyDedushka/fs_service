#ifndef EXPORTTABLESI3K_H
#define EXPORTTABLESI3K_H

#include "abstractexporttable.h"


class ExportTableSi3k: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTableSi3k(AbstractInfoStorage *storage = nullptr);


public slots:
    Q_INVOKABLE void generateTable() override;
    void onStorageChanged(AbstractInfoStorage *storage) override;


private:
    bool createFile() override;
    QString m_defaultPath = "si3k_table.xlsx";
    AbstractInfoStorage *m_storage;
    QXlsx::Document m_xlsx;
};

#endif // ExportTable_H
