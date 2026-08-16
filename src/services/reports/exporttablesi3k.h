// exporttablesi3k.h
#ifndef EXPORTTABLESI3K_H
#define EXPORTTABLESI3K_H

#include "abstractexporttable.h"
#include <xlsxdocument.h>
#include <xlsxformat.h>

class ExportTableSi3k : public AbstractExportTable
{
    Q_OBJECT

public:
    explicit ExportTableSi3k(IExportDataProvider *dataProvider, QObject *parent = nullptr);

public slots:
    void generateTable() override;
    void setTableSettings(uint timeStep, bool headersOnEachPage) override;

private:
    void initTable();
    void generateHeader();
    bool createFile();

    QString m_defaultPath = "table_si3k.xlsx";
    uint m_timeStep = 1;
    uint m_row = 1;
    bool m_headersOnEachPage = false;
    static constexpr int m_maxPerPage = 41;

    QXlsx::Format m_fmtTitle;
    QXlsx::Format m_fmtLabel;
    QXlsx::Format m_fmtHeader;
    QXlsx::Format m_fmtCell;
    QXlsx::Format m_fmtCellOdd;
    QXlsx::Format m_fmtCellEven;
    QXlsx::Document m_xlsx;
};

#endif