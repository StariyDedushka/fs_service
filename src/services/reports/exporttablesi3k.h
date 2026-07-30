#ifndef EXPORTTABLESI3K_H
#define EXPORTTABLESI3K_H

#include "abstractexporttable.h"


class ExportTableSi3k: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTableSi3k(UnifiedInfoStorage *storage);


public slots:
    Q_INVOKABLE void generateTable() override;
    Q_INVOKABLE void setTableSettings(uint timeStep, bool headersOnEachPage) override;


private:
    void initTable();
    void generateHeader() override;
    bool createFile() override;
    QString m_defaultPath = "table_si3k.xlsx";
    UnifiedInfoStorage *m_storage;
    uint m_timeStep = 1;
    uint m_row = 1;
    uint m_page = 0;
    bool m_headersOnEachPage = false;
    const int m_maxPerPage = 41;
    QXlsx::Format m_fmtTitle;

    QXlsx::Format m_fmtLabel;
    QXlsx::Format m_fmtHeader;
    QXlsx::Format m_fmtCell;
    QXlsx::Format m_fmtCellOdd;
    QXlsx::Format m_fmtCellEven;
    QXlsx::Document m_xlsx;
};

#endif // ExportTable_H
