// exporttable212.cpp
#include "exporttable212.h"
#include <QDir>
#include <QDateTime>
#include "logging.h"

ExportTable212::ExportTable212(IExportDataProvider *dataProvider, QObject *parent)
    : AbstractExportTable(dataProvider, parent)
{
}

void ExportTable212::generateTable()
{
    if (!m_dataProvider) {
        Logger::logError("ExportTable212: data provider is null");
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

    // Which sensor's readings/control range this table represents -- matches the
    // "Датчик: Внутренний/Внешний" choice already used by the PDF report's chart
    // (ExportManager::buildChartSeries()) and header checkboxes. Previously this
    // table always hardcoded the internal sensor, regardless of that choice.
    const bool external = m_dataProvider->getIsExternalSensor();

    const auto data = m_dataProvider->getLogData();

    // Violations are computed from the values actually printed against the ranges
    // shown in the header -- for the SELECTED sensor (the old code used the internal
    // pre-scored flags even for an external-sensor report, and ignored humidity
    // altogether: with Rh 25..45 % against a 65..80 % range every row still said
    // "Нет", customer complaint R15).
    const Sensors::ReadingType tempType =
        external ? Sensors::TemperatureOut : Sensors::TemperatureIn;
    const Sensors::ReadingType humidType =
        external ? Sensors::HumidityOut : Sensors::HumidityIn;
    const double tempLower = m_dataProvider->getControlRangeLower(tempType);
    const double tempUpper = m_dataProvider->getControlRangeUpper(tempType);
    const double humidLower = m_dataProvider->getControlRangeLower(humidType);
    const double humidUpper = m_dataProvider->getControlRangeUpper(humidType);
    const bool tempControlled = tempLower != tempUpper;
    const bool humidControlled = humidLower != humidUpper;
    const bool anyControl = tempControlled || humidControlled;

    for (const auto &entry : data) {
        const double temperature = external ? entry.tempCOut : entry.tempCIn;
        const double humidity = external ? entry.humidityOut : entry.humidityIn;
        m_xlsx->write(m_row, 1,
                     QDateTime::fromSecsSinceEpoch(entry.timestamp).toString("dd.MM.yy hh:mm"),
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        m_xlsx->write(m_row, 2,
                     QString::number(temperature, 'f', 1),
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        m_xlsx->write(m_row, 3,
                     QString::number(humidity, 'f', 1),
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        const bool violation = (tempControlled
                                    && (temperature < tempLower || temperature > tempUpper))
                               || (humidControlled
                                   && (humidity < humidLower || humidity > humidUpper));
        m_xlsx->write(m_row, 4,
                     violation ? "Да" : "Нет",
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        m_xlsx->write(m_row, 5,
                     anyControl ? "Да" : "Нет",
                     m_row % 2 == 0 ? m_fmtCellEven : m_fmtCellOdd);
        ++m_row;
    }

    if (!m_xlsx->saveAs(m_defaultPath)) {
        Logger::logError("ExportTable212: Failed to save xlsx: " + m_defaultPath);
        emit generationError();
        return;
    }

    Logger::logInfo("ExportTable212: Finished generating report: " + m_defaultPath);
    openOutputFile(m_defaultPath);
    emit generated();
}

bool ExportTable212::createFile()
{
    if (!m_outputPathSet)
        m_defaultPath = QDir::currentPath() + "/temperature_report_212.xlsx";
    Logger::logInfo("ExportTable212: Set report path: " + m_defaultPath);
    return true;
}

void ExportTable212::setTableSettings(uint timeStep, bool headersOnEachPage)
{
    m_timeStep = timeStep;
    m_headersOnEachPage = headersOnEachPage;
}

void ExportTable212::generateHeader()
{
    if (!m_dataProvider) return;

    const bool external = m_dataProvider->getIsExternalSensor();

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

    // Строка 4: Датчик (внутренний/внешний) -- same choice already used by the PDF
    // report's chart and header checkboxes; previously not shown in this table at all.
    m_xlsx->write(m_row, 1, "Датчик", m_fmtLabel);
    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 2, m_row, 5), m_fmtCell);
    m_xlsx->write(m_row, 2, external ? "Внешний" : "Внутренний", m_fmtCell);
    ++m_row;

    // Строка 5: Заголовки колонок
    m_xlsx->write(m_row, 1, "Дата/время",  m_fmtHeader);
    m_xlsx->write(m_row, 2, "T,°С",        m_fmtHeader);
    m_xlsx->write(m_row, 3, "Влажность, %", m_fmtHeader);
    m_xlsx->write(m_row, 4, "Нарушение",   m_fmtHeader);
    m_xlsx->write(m_row, 5, "Контроль",    m_fmtHeader);
    ++m_row;

    // Строка 6: Диапазоны контроля температуры/влажности -- reads the same
    // sensor (internal/external) as the "Датчик" row and the data columns above,
    // instead of always the internal sensor's range regardless of that choice.
    m_xlsx->write(m_row, 1, "Диапазоны контроля", m_fmtLabel);
    const Sensors::ReadingType tempType = external ? Sensors::TemperatureOut : Sensors::TemperatureIn;
    const Sensors::ReadingType humidType = external ? Sensors::HumidityOut : Sensors::HumidityIn;
    // Equal bounds mean "контроль выключен": the device itself stores -110 for that
    // (reference tool FSTool) and shows dashes -- printing "-110.0 до -110.0" was
    // customer complaint R13. 0,0 is the same "off" state for other paths.
    auto normRange = [this](Sensors::ReadingType type, const QString &unit) {
        const double lower = m_dataProvider->getControlRangeLower(type);
        const double upper = m_dataProvider->getControlRangeUpper(type);
        if (lower == upper)
            return QStringLiteral("-");
        return QStringLiteral("с %1 до %2 %3")
            .arg(QString::number(lower, 'f', 0), QString::number(upper, 'f', 0), unit);
    };
    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 2, m_row, 2), m_fmtCell);
    m_xlsx->write(m_row, 2, normRange(tempType, QStringLiteral("°C")), m_fmtCell);

    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 3, m_row, 3), m_fmtCell);
    m_xlsx->write(m_row, 3, normRange(humidType, QStringLiteral("%")), m_fmtCell);

    m_xlsx->mergeCells(QXlsx::CellRange(m_row, 4, m_row, 5), m_fmtCell);
    m_xlsx->write(m_row, 4, "", m_fmtCell);
    ++m_row;
}

void ExportTable212::initTable()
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
    m_xlsx->setColumnWidth(3, 16); // Влажность, %
    m_xlsx->setColumnWidth(4, 16); // Нарушение
    m_xlsx->setColumnWidth(5, 14); // Контроль
}