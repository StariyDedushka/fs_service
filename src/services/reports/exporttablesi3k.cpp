#include "exporttablesi3k.h"

ExportTableSi3k::ExportTableSi3k(AbstractInfoStorage *storage)
    : m_storage(storage) {
}

void ExportTableSi3k::generateTable() {
    QXlsx::Document xlsx;

    // --- Форматы ---
    QXlsx::Format fmtTitle;
    fmtTitle.setFontBold(true);
    fmtTitle.setFontSize(14);
    fmtTitle.setPatternBackgroundColor(QColor(210, 210, 210));
    fmtTitle.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtTitle.setVerticalAlignment(QXlsx::Format::AlignVCenter);
    fmtTitle.setBorderStyle(QXlsx::Format::BorderThin);

    QXlsx::Format fmtLabel;
    fmtLabel.setFontBold(true);
    fmtLabel.setFontSize(12);
    fmtLabel.setPatternBackgroundColor(QColor(225, 225, 225));
    fmtLabel.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtLabel.setBorderStyle(QXlsx::Format::BorderThin);

    QXlsx::Format fmtHeader;
    fmtHeader.setFontBold(true);
    fmtHeader.setFontSize(12);
    fmtHeader.setPatternBackgroundColor(QColor(225, 225, 225));
    fmtHeader.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtHeader.setBorderStyle(QXlsx::Format::BorderThin);

    QXlsx::Format fmtCell;
    fmtCell.setBorderStyle(QXlsx::Format::BorderThin);
    fmtCell.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    fmtCell.setFontSize(12);
    fmtCell.setPatternBackgroundColor(QColor(225, 225, 225));

    QXlsx::Format fmtCellOdd;
    fmtCellOdd.setFontSize(12);
    fmtCellOdd.setBorderStyle(QXlsx::Format::BorderThin);
    fmtCellOdd.setPatternBackgroundColor(QColor(255, 255, 255));
    fmtCellOdd.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    QXlsx::Format fmtCellEven;
    fmtCellEven.setFontSize(12);
    fmtCellEven.setBorderStyle(QXlsx::Format::BorderThin);
    fmtCellEven.setPatternBackgroundColor(QColor(235, 235, 235));
    fmtCellEven.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    // --- Ширина колонок ---
    xlsx.setColumnWidth(1, 22); // Дата/время
    xlsx.setColumnWidth(2, 12); // T,°C
    xlsx.setColumnWidth(3, 14); // Нарушение
    xlsx.setColumnWidth(4, 12); // Контроль

    int row = 1;

    // Строка 1: Заголовок
    xlsx.mergeCells(QXlsx::CellRange(row, 1, row, 4), fmtTitle);
    xlsx.write(row, 1, "ТАБЛИЦА ТЕМПЕРАТУРЫ ТЕРМОРЕГИСТРАТОРА СИ-3К", fmtTitle);
    ++row;

    // Строка 2: Серийный номер
    xlsx.write(row, 1, "Серийный №", fmtLabel);
    xlsx.mergeCells(QXlsx::CellRange(row, 2, row, 4), fmtCell);
    xlsx.write(row, 2, m_storage->getSn(), fmtCell);
    ++row;

    // Строка 3: Период
    xlsx.write(row, 1, "Промежуток", fmtLabel);
    const QString period = "с " +
                           QDateTime::fromSecsSinceEpoch(m_storage->getLogStartTime()).toString("dd.MM.yy hh:mm") +
                           " по " +
                           QDateTime::fromSecsSinceEpoch(m_storage->getLogEndTime()).toString("dd.MM.yy hh:mm");
    xlsx.mergeCells(QXlsx::CellRange(row, 2, row, 4), fmtCell);
    xlsx.write(row, 2, period, fmtCell);
    ++row;

    // Строка 4: Заголовки колонок
    xlsx.write(row, 1, "Дата/время",  fmtHeader);
    xlsx.write(row, 2, "T,°С",        fmtHeader);
    xlsx.write(row, 3, "Нарушение",   fmtHeader);
    xlsx.write(row, 4, "Контроль",    fmtHeader);
    ++row;

    // Строка 5: Норма
    xlsx.write(row, 1, "Норма", fmtLabel);
    const QString norm = "с " +
                         QString::number(m_storage->getControlRangeLower("temperature"), 'f', 1) +
                         " до " +
                         QString::number(m_storage->getControlRangeUpper("temperature"), 'f', 1);
    xlsx.mergeCells(QXlsx::CellRange(row, 2, row, 4), fmtCell);
    xlsx.write(row, 2, norm, fmtCell);
    ++row;

    // Строки с данными
    for (const auto& entry : m_storage->getLogData()) {
        xlsx.write(row, 1,
                   QDateTime::fromSecsSinceEpoch(entry.timestamp).toString("dd.MM.yy hh:mm"),
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        xlsx.write(row, 2,
                   QString::number(entry.tempC, 'f', 1),
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        xlsx.write(row, 3,
                   entry.outofbounds ? "Да" : "Нет",
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        xlsx.write(row, 4,
                   "Да",
                   row % 2 == 0 ? fmtCellEven : fmtCellOdd);
        ++row;
    }

    if (!xlsx.saveAs(m_defaultPath)) {
        Logger::logError("Failed to save xlsx: " + m_defaultPath.toStdString());
        emit generationError();
        return;
    }

    emit tableGenerated();
    Logger::logInfo("Finished generating report: " + m_defaultPath.toStdString());
}

void ExportTableSi3k::onStorageChanged(AbstractInfoStorage *storage) {
    if (m_storage != storage) {
        m_storage = storage;
        Logger::logInfo("Changed active storage in ExportTableSi3k");
    }
}

bool ExportTableSi3k::createFile() {
    m_defaultPath = QDir::currentPath() + "/temperature_report.xlsx";
    Logger::logInfo("Set report path: " + m_defaultPath.toStdString());
    return true;
}