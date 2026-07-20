#ifndef EXPORTTABLE212_H
#define EXPORTTABLE212_H

#include "abstractexporttable.h"


class ExportTable212: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTable212(UnifiedInfoStorage *storage);


public slots:
    Q_INVOKABLE void generateTable() override;
    Q_INVOKABLE void setTableSettings(uint timeStep, bool headersOnEachPage) override { return; }


private:
    void initTable();
    void generateHeader() override;
    bool createFile() override;
    QString m_defaultPath = "table_212.xlsx";
    UnifiedInfoStorage *m_storage;
    uint m_timeStep = 1;
    uint m_row = 1;
    uint m_page = 0;
    bool m_headersOnEachPage = false;

    QXlsx::Format m_fmtTitle;
    QXlsx::Format m_fmtLabel;
    QXlsx::Format m_fmtHeader;
    QXlsx::Format m_fmtCell;
    QXlsx::Format m_fmtCellOdd;
    QXlsx::Format m_fmtCellEven;
    QXlsx::Document m_xlsx;
};

#endif // ExportTable_H
