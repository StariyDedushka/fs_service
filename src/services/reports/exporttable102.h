// exporttable102.h
#ifndef EXPORTTABLE102_H
#define EXPORTTABLE102_H

#include "abstractexporttable.h"
#include <xlsxdocument.h>
#include <xlsxformat.h>

class ExportTable102 : public AbstractExportTable
{
    Q_OBJECT

public:
    explicit ExportTable102(IExportDataProvider *dataProvider, QObject *parent = nullptr);

public slots:
    void generateTable() override;
    void setTableSettings(uint timeStep, bool headersOnEachPage) override;

private:
    void initTable();
    void generateHeader();
    bool createFile();

    QString m_defaultPath = "table_102.xlsx";
    uint m_timeStep = 1;
    uint m_row = 1;
    bool m_headersOnEachPage = false;

    QXlsx::Format m_fmtTitle;
    QXlsx::Format m_fmtLabel;
    QXlsx::Format m_fmtHeader;
    QXlsx::Format m_fmtCell;
    QXlsx::Format m_fmtCellOdd;
    QXlsx::Format m_fmtCellEven;
    QXlsx::Document m_xlsx;
};

#endif