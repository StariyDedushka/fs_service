// exporttable102.h
#ifndef EXPORTTABLE102_H
#define EXPORTTABLE102_H

#include "abstractexporttable.h"
#include <xlsxdocument.h>
#include <xlsxformat.h>
#include <memory>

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
    // Recreated fresh at the top of every generateTable() call — QXlsx::Document has
    // no clear()/reset() and Q_DISABLE_COPY rules out reassigning a value member, so
    // a unique_ptr is the way to get a clean document on each (reused, long-lived)
    // exporter instance's repeated calls.
    std::unique_ptr<QXlsx::Document> m_xlsx;
};

#endif