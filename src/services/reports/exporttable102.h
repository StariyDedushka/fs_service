#ifndef EXPORTTABLE1X02H_H
#define EXPORTTABLE1X02H_H

#include "abstractexporttable.h"


class ExportTable102: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTable102(UnifiedInfoStorage *storage = nullptr);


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
