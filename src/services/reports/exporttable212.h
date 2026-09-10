// exporttable212.h
#ifndef EXPORTTABLE212_H
#define EXPORTTABLE212_H

#include "abstractexporttable.h"
#include <xlsxdocument.h>
#include <xlsxformat.h>
#include <memory>

class ExportTable212 : public AbstractExportTable
{
    Q_OBJECT

public:
    explicit ExportTable212(IExportDataProvider *dataProvider, QObject *parent = nullptr);

public slots:
    void generateTable() override;
    void setTableSettings(uint timeStep, bool headersOnEachPage) override;
    void setOutputPath(const QString &path) override { m_defaultPath = path; m_outputPathSet = true; }

private:
    void initTable();
    void generateHeader();
    bool createFile();

    QString m_defaultPath = "table_212.xlsx";
    // createFile()'s own CWD-based default is only applied if setOutputPath() was
    // never called (e.g. a test driving this exporter directly, without ExportManager).
    bool m_outputPathSet = false;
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