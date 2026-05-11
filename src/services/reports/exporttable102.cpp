#include "exporttable102.h"

ExportTable102::ExportTable102(UnifiedInfoStorage *storage)
    : m_storage(storage) {
}

void ExportTable102::generateTable() {
    QXlsx::Document xlsx;

    // --- Formats for the table sections ---
    // Table title format
    QXlsx::Format fmtTitle;
    fmtTitle.setFontBold(true);
    fmtTitle.setFontSize(14);
    fmtTitle.setPatternBackgroundColor(QColor(210, 210, 210));
    fmtTitle.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtTitle.setVerticalAlignment(QXlsx::Format::AlignVCenter);
    fmtTitle.setBorderStyle(QXlsx::Format::BorderThin);

    // Device parameters label format
    QXlsx::Format fmtLabel;
    fmtLabel.setFontBold(true);
    fmtLabel.setFontSize(12);
    fmtLabel.setPatternBackgroundColor(QColor(225, 225, 225));
    fmtLabel.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtLabel.setBorderStyle(QXlsx::Format::BorderThin);

    // Table column headers format
    QXlsx::Format fmtHeader;
    fmtHeader.setFontBold(true);
    fmtHeader.setFontSize(12);
    fmtHeader.setPatternBackgroundColor(QColor(225, 225, 225));
    fmtHeader.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtHeader.setBorderStyle(QXlsx::Format::BorderThin);

    // Table cells format
    QXlsx::Format fmtCell;
    fmtCell.setBorderStyle(QXlsx::Format::BorderThin);
    fmtCell.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtCell.setFontSize(12);
    fmtCell.setPatternBackgroundColor(QColor(225, 225, 225));

    // Odd row cells' format
    QXlsx::Format fmtCellOdd;
    fmtCellOdd.setFontSize(12);
    fmtCellOdd.setBorderStyle(QXlsx::Format::BorderThin);
    fmtCellOdd.setPatternBackgroundColor(QColor(255, 255, 255));
    fmtCellOdd.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    // Even row cells' format
    QXlsx::Format fmtCellEven;
    fmtCellEven.setFontSize(12);
    fmtCellEven.setBorderStyle(QXlsx::Format::BorderThin);
    fmtCellEven.setPatternBackgroundColor(QColor(235, 235, 235));
    fmtCellEven.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    // --- Column width ---
    xlsx.setColumnWidth(1, 22); // Дата/время
    xlsx.setColumnWidth(2, 12); // T,°C
    xlsx.setColumnWidth(3, 14); // Нарушение
    xlsx.setColumnWidth(4, 12); // Контроль

    int row = 1;

    // Row 1: Header
    xlsx.mergeCells(QXlsx::CellRange(row, 1, row, 4), fmtTitle);
    xlsx.write(row, 1, "ТАБЛИЦА ТЕМПЕРАТУРЫ ТЕРМОРЕГИСТРАТОРА СИ-3К", fmtTitle);
    ++row;

    // Row 2: Serial number
    xlsx.write(row, 1, "Серийный №", fmtLabel);
    xlsx.mergeCells(QXlsx::CellRange(row, 2, row, 4), fmtCell);
    xlsx.write(row, 2, m_storage->getSn(), fmtCell);
    ++row;

    // Row 3: Time period
    xlsx.write(row, 1, "Промежуток", fmtLabel);
    const QString period = "с " +
                           m_storage->getLogStartTimeString() +
                           " по " +
                           m_storage->getLogEndTimeString();
    xlsx.mergeCells(QXlsx::CellRange(row, 2, row, 4), fmtCell);
    xlsx.write(row, 2, period, fmtCell);
    ++row;

    // Row 4: Column headers
    xlsx.write(row, 1, "Дата/время",  fmtHeader);
    xlsx.write(row, 2, "T,°С",        fmtHeader);
    xlsx.write(row, 3, "Нарушение",   fmtHeader);
    xlsx.write(row, 4, "Контроль",    fmtHeader);
    ++row;

    // Row 5: Control range
    xlsx.write(row, 1, "Норма", fmtLabel);
    const QString norm = "с " +
                         QString::number(m_storage->getControlRangeLower(Sensors::TemperatureIn), 'f', 1) +
                         " до " +
                         QString::number(m_storage->getControlRangeUpper(Sensors::TemperatureIn), 'f', 1);
    xlsx.mergeCells(QXlsx::CellRange(row, 2, row, 4), fmtCell);
    xlsx.write(row, 2, norm, fmtCell);
    ++row;

    // Data points
    for (const auto& entry : m_storage->getLogData()) {
        xlsx.write(row, 1,
                   QDateTime::fromSecsSinceEpoch(entry.timestamp).toString("dd.MM.yy hh:mm"),
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        xlsx.write(row, 2,
                   QString::number(entry.tempCIn, 'f', 1),
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        xlsx.write(row, 3,
                   entry.tooHot || entry.tooCold ? "Да" : "Нет",
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        xlsx.write(row, 4,
                   "Да",
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        ++row;
    }

    if (!xlsx.saveAs(m_defaultPath)) {
        Logger::logError("Failed to save xlsx: " + m_defaultPath);
        return;
    }

    Logger::logInfo("Finished generating report: " + m_defaultPath);
}


bool ExportTable102::createFile() {
    m_defaultPath = QDir::currentPath() + "/temperature_report.xlsx";
    Logger::logInfo("Set report path: " + m_defaultPath);
    return true;
}