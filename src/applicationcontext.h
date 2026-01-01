#include <QtCore>
#include "serial/exportdatafrombytes.h"
#include "serial/serialportmanager.h"
#include "reports/exportcsv.h"
#include "reports/graphics.h"
#include "reports/journal.h"

class ApplicationContext {
private:

    // serial
    std::shared_ptr<ExportDataFromBytes> binaryExporter;
    std::shared_ptr<SerialPortManager> portManager;

    // reports
    std::shared_ptr<ExportCSV> CsvExporter;
    std::shared_ptr<Graphics> chartDrawer;
    std::shared_ptr<Journal> journalManager;

    // UI

    // main page
    std::shared_ptr<QObject> btn_burger;
    std::shared_ptr<QObject> btn_charts;
    std::shared_ptr<QObject> btn_reports;
    std::shared_ptr<QObject> line_table_period;
    std::shared_ptr<QObject> line_table_delay;

    // top tabs
    std::shared_ptr<QObject> btn_tab_device;
    std::shared_ptr<QObject> btn_tab_charts;
    std::shared_ptr<QObject> btn_tab_reports;
    std::shared_ptr<QObject> btn_tab_help;

public:
    ApplicationContext();
    ~ApplicationContext();

};
