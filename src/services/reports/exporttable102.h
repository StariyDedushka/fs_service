#ifndef EXPORTTABLE1X02H_H
#define EXPORTTABLE1X02H_H

#include "abstractexporttable.h"


class ExportTable102: public AbstractExportTable
{
    Q_OBJECT

public:
    ExportTable102(UnifiedInfoStorage *storage);
    // void toPDF() override;


public slots:
    /**
     * @brief generates an XLSX table from the device's received data
     * @details uses an QXlsx-1.5.0 library to generate a table of data received from the 102 device:
     * temperature and humidity data points
     */
    Q_INVOKABLE void generateTable() override;


private:
    bool createFile() override;
    QString m_defaultPath = "table_102.xlsx";
    UnifiedInfoStorage *m_storage;
    QXlsx::Document m_xlsx;
};

#endif // ExportTable_H
