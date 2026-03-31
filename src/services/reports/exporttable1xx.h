#ifndef EXPORTTABLE1XX_H
#define EXPORTTABLE1XX_H

#include "abstractexporttable.h"


class ExportTable1xx: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTable1xx(AbstractInfoStorage *storage = nullptr);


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