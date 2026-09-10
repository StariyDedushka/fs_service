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
    void setOutputPath(const QString &path) override { m_defaultPath = path; m_outputPathSet = true; }

private:
    void initTable();
    void generateHeader();
    bool createFile();

    QString m_defaultPath = "table_si3k.xlsx";
    // createFile()'s own CWD-based default is only applied if setOutputPath() was
    // never called (e.g. a test driving this exporter directly, without ExportManager).
    bool m_outputPathSet = false;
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