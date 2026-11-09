// exporttable102.cpp
#include "exporttable102.h"
#include <QDir>
#include <QDateTime>
#include "logging.h"

ExportTable102::ExportTable102(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractExportTable(dataProvider, parent)
{
}

void ExportTable102::generateTable()
{
    if (!m_dataProvider) {
        Logger::logError("ExportTable102: data provider is null");
        emit generationError();
        return;
    }

    // Fresh document + row cursor on every call — this instance is reused for the
    // lifetime of the app (ExportManager registers it once), so without this a
    // second generation would keep stale rows from a longer first run, and (before
    // this reset existed) crashed outright with a QXlsx row-0 assertion.
    m_xlsx = std::make_unique<QXlsx::Document>();
    m_row = 1;

    initTable();
    createFile();
    generateHeader();

    const auto data = m_dataProvider->getLogData();

    // Violations are computed from the values actually printed against the ranges
    // shown in the header. The pre-scored flags could be stale (ranges changed after
    // download) and, for 212, ignored humidity entirely (complaint R15: every row
    // said "Нет" while Rh was 25..45 % against a 65..80 % range).
    const double tempLower = m_dataProvider->getControlRangeLower(Sensors::TemperatureIn);
    const double tempUpper = m_dataProvider->getControlRangeUpper(Sensors::TemperatureIn);
    const double humidLower = m_dataProvider->getControlRangeLower(Sensors::HumidityIn);
    const double humidUpper = m_dataProvider->getControlRangeUpper(Sensors::HumidityIn);
    const bool tempControlled = tempLower != tempUpper;
    const bool humidControlled = humidLower != humidUpper;
    const bool anyControl = tempControlled || humidControlled;

    for (const auto &entry : data) {
        m_xlsx->write(m_row, 1,
                     QDateTime::fromSecsSinceEpoch(entry.timestamp).toString("dd.MM.yy hh:mm"),
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        m_xlsx->write(m_row, 2,
                     QString::number(entry.tempCIn, 'f', 1),
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        // 102 logs humidity too (Protocol102::parseTemperatureHumidity decodes
        // humidityIn/humidityOut; the device has a humidity control range as well) --
        // the table simply never showed it, which is customer complaint R3.
        m_xlsx->write(m_row, 3,
                     QString::number(entry.humidityIn, 'f', 1),
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        const bool violation = (tempControlled
                                    && (entry.tempCIn < tempLower || entry.tempCIn > tempUpper))
                               || (humidControlled
                                   && (entry.humidityIn < humidLower || entry.humidityIn > humidUpper));
        m_xlsx->write(m_row, 4,
                     violation ? "Да" : "Нет",
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        m_xlsx->write(m_row, 5,
                     anyControl ? "Да" : "Нет",
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        ++m_row;
    }

    if (!m_xlsx->saveAs(m_defaultPath)) {
        Logger::logError("ExportTable102: Failed to save xlsx: " + m_defaultPath);
        emit generationError();
        return;
    }

    Logger::logInfo("ExportTable102: Finished generating report: " + m_defaultPath);
    openOutputFile(m_defaultPath);
    emit generated();
}

bool ExportTable102::createFile()
{
    if (!m_outputPathSet)
        m_defaultPath = QDir::currentPath() + "/temperature_report_102.xlsx";
    Logger::logInfo("ExportTable102: Set report path: " + m_defaultPath);
    return true;
}

void ExportTable102::setTableSettings(uint timeStep, bool headersOnEachPage)
{
    m_timeStep = timeStep;
    m_headersOnEachPage = headersOnEachPage;
}

void ExportTable102::generateHeader()
{
    if (!m_dataProvider) return;

    // Строка 1: Заголовок
    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 1, m_row, 5), m_fmtTitle);
    m_xlsx->write(m_row, 1, "ТАБЛИЦА ТЕМПЕРАТУРЫ И ВЛАЖНОСТИ ГИГРОМЕТРА", m_fmtTitle);
    ++m_row;

    // Строка 2: Серийный номер
    m_xlsx->write(m_row, 1, "Серийный №", m_fmtLabel);
    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 2, m_row, 5), m_fmtCell);
    m_xlsx->write(m_row, 2, m_dataProvider->getSn(), m_fmtCell);
    ++m_row;

    // Строка 3: Период
    m_xlsx->write(m_row, 1, "Интервал времени", m_fmtLabel);
    const QString period = "с " +
                           m_dataProvider->getLogStartTimeString() +
                           " по " +
                           m_dataProvider->getLogEndTimeString();
    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 2, m_row, 5), m_fmtCell);
    m_xlsx->write(m_row, 2, period, m_fmtCell);
    ++m_row;

    // Строка 4: Заголовки колонок (T + Rh, matching the reference tool's 102 table)
    m_xlsx->write(m_row, 1, "Дата/время",  m_fmtHeader);
    m_xlsx->write(m_row, 2, "T,°С",        m_fmtHeader);
    m_xlsx->write(m_row, 3, "Rh, %",       m_fmtHeader);
    m_xlsx->write(m_row, 4, "Нарушение",   m_fmtHeader);
    m_xlsx->write(m_row, 5, "Контроль",    m_fmtHeader);
    ++m_row;

    // Строка 5: Норма
    m_xlsx->write(m_row, 1, "Диапазоны контроля", m_fmtLabel);
    const auto rangeText = [this](Sensors::ReadingType type, const QString &unit) {
        const double lower = m_dataProvider->getControlRangeLower(type);
        const double upper = m_dataProvider->getControlRangeUpper(type);
        // 0.0..0.0 (and 212's -110 sentinel) both mean "контроль выключен" -- print a
        // dash instead of a meaningless "0.0 до 0.0", matching the device's own "--".
        if (lower == upper)
            return QStringLiteral("-");
        return QStringLiteral("%1 %2 %3 %4")
            .arg(QString::number(lower, 'f', 0), QStringLiteral("до"),
                 QString::number(upper, 'f', 0), unit);
    };
    const QString norm = rangeText(Sensors::TemperatureIn, QStringLiteral("°C"))
                       + QStringLiteral("; ")
                       + rangeText(Sensors::HumidityIn, QStringLiteral("%"));
    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 2, m_row, 5), m_fmtCell);
    m_xlsx->write(m_row, 2, norm, m_fmtCell);
    ++m_row;

    m_controlEnabled = m_dataProvider->getControlRangeLower(Sensors::TemperatureIn)
                            != m_dataProvider->getControlRangeUpper(Sensors::TemperatureIn)
                    || m_dataProvider->getControlRangeLower(Sensors::HumidityIn)
                            != m_dataProvider->getControlRangeUpper(Sensors::HumidityIn);
}

void ExportTable102::initTable()
{
    // Формат заголовка таблицы
    m_fmtTitle.setFontBold(true);
    m_fmtTitle.setFontSize(14);
    m_fmtTitle.setPatternBackgroundColor(QColor(210, 210, 210));
    m_fmtTitle.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtTitle.setVerticalAlignment(QXlsx::Format::AlignVCenter);
    m_fmtTitle.setBorderStyle(QXlsx::Format::BorderThin);

    // Формат подписей параметров устройства
    m_fmtLabel.setFontBold(true);
    m_fmtLabel.setFontSize(12);
    m_fmtLabel.setPatternBackgroundColor(QColor(225, 225, 225));
    m_fmtLabel.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtLabel.setBorderStyle(QXlsx::Format::BorderThin);

    // Формат заголовков колонок
    m_fmtHeader.setFontBold(true);
    m_fmtHeader.setFontSize(12);
    m_fmtHeader.setPatternBackgroundColor(QColor(225, 225, 225));
    m_fmtHeader.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtHeader.setBorderStyle(QXlsx::Format::BorderThin);

    // Формат ячеек (общий)
    m_fmtCell.setBorderStyle(QXlsx::Format::BorderThin);
    m_fmtCell.setHorizontalAlignment(QXlsx::Format::AlignHCenter);
    m_fmtCell.setFontSize(12);
    m_fmtCell.setPatternBackgroundColor(QColor(225, 225, 225));

    // Формат нечётных строк
    m_fmtCellOdd.setFontSize(12);
    m_fmtCellOdd.setBorderStyle(QXlsx::Format::BorderThin);
    m_fmtCellOdd.setPatternBackgroundColor(QColor(255, 255, 255));
    m_fmtCellOdd.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    // Формат чётных строк
    m_fmtCellEven.setFontSize(12);
    m_fmtCellEven.setBorderStyle(QXlsx::Format::BorderThin);
    m_fmtCellEven.setPatternBackgroundColor(QColor(235, 235, 235));
    m_fmtCellEven.setHorizontalAlignment(QXlsx::Format::AlignHCenter);

    // Ширина колонок
    m_xlsx->setColumnWidth(1, 22); // Дата/время
    m_xlsx->setColumnWidth(2, 14); // T,°C
    m_xlsx->setColumnWidth(3, 14); // Rh, %
    m_xlsx->setColumnWidth(4, 16); // Нарушение
    m_xlsx->setColumnWidth(5, 14); // Контроль
}