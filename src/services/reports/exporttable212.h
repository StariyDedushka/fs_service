// exporttable212.h
#ifndef EXPORTTABLE212_H
#define EXPORTTABLE212_H

#include "abstractexporttable.h"
#include <xlsxdocument.h>
#include <xlsxformat.h>

class ExportTable212 : public AbstractExportTable
{
    Q_OBJECT

public:
    explicit ExportTable212(IExportDataProvider *dataProvider, QObject *parent = nullptr);

public slots:
    void generateTable() override;
    void setTableSettings(uint timeStep, bool headersOnEachPage) override;

private:
    void initTable();
    void generateHeader();
    bool createFile();

    QString m_defaultPath = "table_212.xlsx";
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