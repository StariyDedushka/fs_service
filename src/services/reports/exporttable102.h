#ifndef EXPORTTABLE1X02H_H
#define EXPORTTABLE1X02H_H

#include "abstractexporttable.h"


class ExportTable102: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTable102(UnifiedInfoStorage *storage);


public slots:
    /**
     * @brief generates an m_xlsx table from the device's received data
     * @details uses an QXlsx-1.5.0 library to generate a table of data received from the 102 device:
     * temperature and humidity data points
     */
    Q_INVOKABLE void generateTable() override;
    void setTableSettings(uint timeStep, bool headersOnEachPage) override { return; }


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
