#include "exporttablesi3k.h"

ExportTableSi3k::ExportTableSi3k(UnifiedInfoStorage *storage)
    : m_storage(storage) {
}

void ExportTableSi3k::generateTable() {
    initTable();
    auto data = m_storage->getLogData();
    // Строки с данными
    for (int i = 0, k = 0; i < data.size() - (m_timeStep - 1); i += m_timeStep, k++) {
        if(k % m_maxPerPage == 0)
            generateHeader();
        auto entry = data.at(i);
        m_xlsx.write(m_row, 1,
               QDateTime::fromSecsSinceEpoch(entry.timestamp).toString("dd.MM.yy hh:mm"),
               m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        QString nonInspection = QString::number(entry.tempCIn, 'f', 1);
        QString inspection = "|" + nonInspection + "|";
        QString str = entry.isInspectionPoint ? inspection : nonInspection;
        m_xlsx.write(m_row, 2,
               str,
               m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        m_xlsx.write(m_row, 3,
               entry.tooCold || entry.tooHot ? "Да" : "Нет",
               m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        m_xlsx.write(m_row, 4,
               "Да",
               m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        ++m_row;
}


    if (!m_xlsx.saveAs(m_defaultPath)) {
        Logger::logError("Failed to save xlsx: " + m_defaultPath);
        emit generationError();
        return;
    }

    emit generated();
    Logger::logInfo("Finished generating report: " + m_defaultPath);
    m_row = 0;
}

bool ExportTableSi3k::createFile() {
    m_defaultPath = QDir::currentPath() + "/temperature_report_si3k.xlsx";
    Logger::logInfo("Set report path: " + m_defaultPath);
    return true;
}

void ExportTableSi3k::setTableSettings(uint timeStep, bool headersOnEachPage) {
    m_headersOnEachPage = headersOnEachPage;
    m_timeStep = timeStep;
}

void ExportTableSi3k::generateHeader() {

    // Строка 1: Заголовок
    m_xlsx.mergeCells(QXlsx::CellRange(m_row, 1, m_row, 4), m_fmtTitle);
    m_xlsx.write(m_row, 1, "ТАБЛИЦА ТЕМПЕРАТУРЫ ТЕРМОРЕГИСТРАТОРА СИ-3К", m_fmtTitle);
    ++m_row;

    // Строка 2: Серийный номер
    m_xlsx.write(m_row, 1, "Серийный №", m_fmtLabel);
    m_xlsx.mergeCells(QXlsx::CellRange(m_row, 2, m_row, 4), m_fmtCell);
    m_xlsx.write(m_row, 2, m_storage->getSn(), m_fmtCell);
    ++m_row;

    // Строка 3: Период
    m_xlsx.write(m_row, 1, "Промежуток", m_fmtLabel);
    const QString period = "с " +
                           m_storage->getLogStartTimeString() +
                           " по " +
                           m_storage->getLogEndTimeString();
    m_xlsx.mergeCells(QXlsx::CellRange(m_row, 2, m_row, 4), m_fmtCell);
    m_xlsx.write(m_row, 2, period, m_fmtCell);
    ++m_row;

    // Строка 4: Заголовки колонок
    m_xlsx.write(m_row, 1, "Дата/время",  m_fmtHeader);
    m_xlsx.write(m_row, 2, "T,°С",        m_fmtHeader);
    m_xlsx.write(m_row, 3, "Нарушение",   m_fmtHeader);
    m_xlsx.write(m_row, 4, "Контроль",    m_fmtHeader);
    ++m_row;

    // Строка 5: Норма
    m_xlsx.write(m_row, 1, "Норма", m_fmtLabel);
    const QString norm = "с " +
                         QString::number(m_storage->getControlRangeLower(Sensors::TemperatureIn), 'f', 1) +
                         " до " +
                         QString::number(m_storage->getControlRangeUpper(Sensors::TemperatureIn), 'f', 1);
    m_xlsx.mergeCells(QXlsx::CellRange(m_row, 2, m_row, 4), m_fmtCell);
    m_xlsx.write(m_row, 2, norm, m_fmtCell);
    ++m_row;

}

void ExportTableSi3k::initTable() {

    // --- Форматы ---
    m_fmtTitle.setFontBold(true);
    m_fmtTitle.setFontSize(14);
    m_fmtTitle.setPatternBackgroundColor(QColor(210, 210, 210));
    m_fmtTitle.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtTitle.setVerticalAlignment(QXlsx::Format::AlignVCenter);
    m_fmtTitle.setBorderStyle(QXlsx::Format::BorderThin);

    m_fmtLabel.setFontBold(true);
    m_fmtLabel.setFontSize(12);
    m_fmtLabel.setPatternBackgroundColor(QColor(225, 225, 225));
    m_fmtLabel.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtLabel.setBorderStyle(QXlsx::Format::BorderThin);

    m_fmtHeader.setFontBold(true);
    m_fmtHeader.setFontSize(12);
    m_fmtHeader.setPatternBackgroundColor(QColor(225, 225, 225));
    m_fmtHeader.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtHeader.setBorderStyle(QXlsx::Format::BorderThin);

    m_fmtCell.setBorderStyle(QXlsx::Format::BorderThin);
    m_fmtCell.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtCell.setFontSize(12);
    m_fmtCell.setPatternBackgroundColor(QColor(225, 225, 225));

    m_fmtCellOdd.setFontSize(12);
    m_fmtCellOdd.setBorderStyle(QXlsx::Format::BorderThin);
    m_fmtCellOdd.setPatternBackgroundColor(QColor(255, 255, 255));
    m_fmtCellOdd.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    m_fmtCellEven.setFontSize(12);
    m_fmtCellEven.setBorderStyle(QXlsx::Format::BorderThin);
    m_fmtCellEven.setPatternBackgroundColor(QColor(235, 235, 235));
    m_fmtCellEven.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    // --- Ширина колонок ---
    m_xlsx.setColumnWidth(1, 22); // Дата/время
    m_xlsx.setColumnWidth(2, 12); // T,°C
    m_xlsx.setColumnWidth(3, 14); // Нарушение
    m_xlsx.setColumnWidth(4, 12); // Контроль

}