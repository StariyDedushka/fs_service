#include "exporttable.h"
#include <QDateTime>
#include <QDir>

ExportTable::ExportTable(IInfoStorage *storage, QObject *parent)
    : QObject(parent)
    , m_storage(storage) {
}

void ExportTable::generateTable() {
    if (!createFile()) {
        Logger::logError("Failed to create file");
        return;
    }

    if (!m_out) {
        Logger::logError("Failed to create file stream");
        return;
    }

    (*m_out) << "<html>\n"
             << "<head>\n"
             << "<meta charset=\"UTF-8\">\n"
             << "<style>\n"
             << "  table { \n"
             << "    border-collapse: collapse; \n"
             << "    table-layout: fixed; \n"
             << "    width: 100%; \n"
             << "  }\n"
             << "  td, th { \n"
             << "    border: 1px solid #000; \n"
             << "    padding: 8px; \n"
             << "    overflow: hidden; \n"
             << "    text-overflow: ellipsis;\n"
             << "  }\n"
             << "  th { \n"
             << "    background-color: #f2f2f2; \n"
             << "    font-weight: bold; \n"
             << "  }\n"
             << "  .title { \n"
             << "    background-color: #e6e6e6; \n"
             << "    text-align: center; \n"
             << "    font-size: 14pt; \n"
             << "    font-weight: bold; \n"
             << "  }\n"
             << "  .label { \n"
             << "    font-weight: bold; \n"
             << "    background-color: #f9f9f9; \n"
             << "  }\n"
             << "  .col-date { width: 350px; }\n"
             << "  .col-temp { width: 80px; }\n"
             << "  .col-violation { width: 100px; }\n"
             << "  .col-control { width: 80px; }\n"
             << "</style>\n"
             << "</head>\n"
             << "<body>\n"
             << "<table border=\"1\">\n"
             << "  <colgroup>\n"
             << "    <col class=\"col-date\">\n"
             << "    <col class=\"col-temp\">\n"
             << "    <col class=\"col-violation\">\n"
             << "    <col class=\"col-control\">\n"
             << "  </colgroup>\n";

    // Строка 1: Заголовок
    (*m_out) << "  <tr>\n"
             << "    <td colspan=\"4\" class=\"title\">ТАБЛИЦА ТЕМПЕРАТУРЫ ТЕРМОРЕГИСТРАТОРА СИ-3К</td>\n"
             << "  </tr>\n";

    // Строка 2: Серийный номер
    (*m_out) << "  <tr>\n"
             << "    <td class=\"label\">Серийный №</td>\n"
             << "    <td colspan=\"3\" align=\"left\">" << m_storage->getSn() << "</td>\n"
             << "  </tr>\n";

    // Строка 3: Период
    (*m_out) << "  <tr>\n"
             << "    <td class=\"label\">Промежуток</td>\n"
             << "    <td colspan=\"3\">c "
             << QDateTime::fromSecsSinceEpoch(m_storage->getLogStartTime()).toString("dd.MM.yy hh:mm")
             << " по " << QDateTime::fromSecsSinceEpoch(m_storage->getLogEndTime()).toString("dd.MM.yy hh:mm")
             << "</td>\n"
             << "  </tr>\n";

    // Строка 4: Заголовки колонок
    (*m_out) << "  <tr bgcolor=\"#F2F2F2\">\n"
             << "    <th class=\"col-date\">Дата/время</th>\n"
             << "    <th class=\"col-temp\">T,°С</th>\n"
             << "    <th class=\"col-violation\">Нарушение</th>\n"
             << "    <th class=\"col-control\">Контроль</th>\n"
             << "  </tr>\n";

    // Строка 5: Интервал контроля
    (*m_out) << "  <tr>\n"
             << "    <td class=\"label\">Норма</td>\n"
             << "    <td colspan=\"3\">c "
             << QString::number(m_storage->getControlRangeLower("temperature"), 'f', 1)
             << " до " << QString::number(m_storage->getControlRangeUpper("temperature"), 'f', 1)
             << "</td>\n"
             << "  </tr>\n";

    // Строки с данными
    for (auto& entry : m_storage->getLogData()) {
        (*m_out) << "  <tr>\n"
                 << "    <td align=\"center\">" << QDateTime::fromSecsSinceEpoch(entry.timestamp).toString("dd.MM.yy hh:mm") << "</td>\n"
                 << "    <td align=\"center\">" << QString::number(entry.tempC, 'f', 1) << "</td>\n"
                 << "    <td align=\"center\">" << (entry.outofbounds ? "Да" : "Нет") << "</td>\n"
                 << "    <td align=\"center\">Да</td>\n"
                 << "  </tr>\n";
    }

    (*m_out) << "</table>\n"
             << "</body>\n"
             << "</html>";

    m_out->flush();
    m_file.close();

    Logger::logInfo("Finished generating report: " + m_defaultPath.toStdString());
}

void ExportTable::onStorageChanged(IInfoStorage *storage) {
    if(m_storage != storage) {
        m_storage = storage;
        Logger::logInfo("Changed active storage in ExportTable");
    }
}

bool ExportTable::createFile() {
    m_defaultPath = QDir::currentPath() + "/temperature_report.xlsx";

    m_file.setFileName(m_defaultPath);

    if(!m_file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        Logger::logError("Couldn't create a file for writing: " + m_defaultPath.toStdString());
        return false;
    }

    m_out = std::make_unique<QTextStream>(&m_file);
    m_file.write("\xEF\xBB\xBF");

    Logger::logInfo("Opened a file for writing: " + m_defaultPath.toStdString());
    return true;
}