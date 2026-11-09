// exportmanager.cpp
#include "exportmanager.h"
#include "chartexportbridge.h"
#include "reportnaming.h"
#include "logging.h"
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QTimer>

ExportManager::ExportManager(IExportDataProvider *dataProvider, QObject *parent)
    : QObject(parent), m_dataProvider(dataProvider) {}

void ExportManager::registerTable(const QString &id, AbstractExportTable *table)
{
    if (!table || id.isEmpty()) return;
    m_tables[id] = table;
    connect(table, &AbstractExportTable::generated, this, &ExportManager::tableGenerated);
    connect(table, &AbstractExportTable::generationError, this, [this]() {
        emit generationError("Table generation failed");
    });
    emit availableTablesChanged();
}

void ExportManager::registerPdf(const QString &id, AbstractPdfExporter *pdf)
{
    if (!pdf || id.isEmpty()) return;
    m_pdfs[id] = pdf;
    connect(pdf, &AbstractPdfExporter::generated, this, &ExportManager::pdfGenerated);
    connect(pdf, &AbstractPdfExporter::generationError, this, [this]() {
        emit generationError("PDF generation failed");
    });
    emit availablePdfsChanged();
}

void ExportManager::unregisterTable(const QString &id)
{
    if (!m_tables.contains(id)) return;
    if (m_activeTableId == id) {
        m_activeTable = nullptr;
        m_activeTableId.clear();
        emit activeTableChanged();
    }
    m_tables.remove(id);
    emit availableTablesChanged();
}

void ExportManager::unregisterPdf(const QString &id)
{
    if (!m_pdfs.contains(id)) return;
    if (m_activePdfId == id) {
        m_activePdf = nullptr;
        m_activePdfId.clear();
        emit activePdfChanged();
    }
    m_pdfs.remove(id);
    emit availablePdfsChanged();
}

void ExportManager::setActiveTable(const QString &id)
{
    if (m_tables.contains(id) && m_activeTableId != id) {
        m_activeTableId = id;
        m_activeTable = m_tables[id];
        emit activeTableChanged();
    }
}

void ExportManager::setActivePdf(const QString &id)
{
    if (m_pdfs.contains(id) && m_activePdfId != id) {
        m_activePdfId = id;
        m_activePdf = m_pdfs[id];
        emit activePdfChanged();
    }
}

AbstractExportTable* ExportManager::activeTable() const { return m_activeTable; }
AbstractPdfExporter* ExportManager::activePdf() const { return m_activePdf; }

QStringList ExportManager::availableTables() const { return m_tables.keys(); }
QStringList ExportManager::availablePdfs() const { return m_pdfs.keys(); }
QString ExportManager::activeTableType() const { return m_activeTableId; }
QString ExportManager::activePdfType() const { return m_activePdfId; }

QString ExportManager::buildDescriptiveOutputPath(const QString &modelId, const QString &extension) const
{
    QString modelName;
    if (modelId == QStringLiteral("102")) modelName = QStringLiteral("ТМФЦ-102");
    else if (modelId == QStringLiteral("212")) modelName = QStringLiteral("ТМФЦ-212");
    else if (modelId == QStringLiteral("si3k")) modelName = QStringLiteral("СИ-3К");
    else modelName = modelId.isEmpty() ? QStringLiteral("unknown") : modelId;

    QString sn = m_dataProvider ? m_dataProvider->getSn() : QString();
    if (sn.isEmpty())
        sn = QStringLiteral("unknown");

    // getLogStartTimeString()/getLogEndTimeString() are "dd.MM.yyyy hh:mm:ss" —
    // date-only in the filename (matches the agreed format), and ':' isn't valid in
    // a Windows filename anyway. Falls back to the current date if no log period is
    // available (e.g. generation somehow invoked before any data was loaded).
    QString start = m_dataProvider ? m_dataProvider->getLogStartTimeString().section(' ', 0, 0) : QString();
    QString end = m_dataProvider ? m_dataProvider->getLogEndTimeString().section(' ', 0, 0) : QString();
    if (start.isEmpty()) start = QDate::currentDate().toString("dd.MM.yyyy");
    if (end.isEmpty()) end = QDate::currentDate().toString("dd.MM.yyyy");

    const QString folder = m_reportDirectory.isEmpty() ? QDir::currentPath() + "/reports"
                                                       : m_reportDirectory;
    QDir().mkpath(folder);

    // 212 has two independent sensors, and its internal/external reports are genuinely
    // separate files whose names were otherwise identical -- generating one and then
    // the other silently overwrote the first (customer complaint R14). The suffix
    // matches the reference tool's own journal naming (_in/_out). 102 has no external
    // sensor, so its file names stay exactly as before.
    QString sensorSuffix;
    if (modelId == QStringLiteral("212") && m_dataProvider)
        sensorSuffix = m_dataProvider->getIsExternalSensor() ? QStringLiteral("_out")
                                                            : QStringLiteral("_in");

    return folder + "/"
           + ReportNaming::buildFileName(modelName, sn, start, end, extension, sensorSuffix);
}

void ExportManager::generateTable()
{
    if (m_activeTable) {
        m_activeTable->setOutputPath(buildDescriptiveOutputPath(m_activeTableId, QStringLiteral("xlsx")));
        m_activeTable->generateTable();
    } else {
        emit generationError("No active table exporter");
    }
}

void ExportManager::generatePdf()
{
    if (!m_activePdf) {
        emit generationError("No active PDF exporter");
        return;
    }

    m_activePdf->setOutputPath(buildDescriptiveOutputPath(m_activePdfId, QStringLiteral("pdf")));

    // All three models now go through the same synchronous ChartExportBridge
    // capture -- si3k used to read a separately/asynchronously-written chart.png
    // disk file instead (a stale-data race, see docs/claude/chart-export.md and
    // task-state.md's si3k migration entry). si3k has no humidity data at all
    // (temperature-only device), so it only ever requests the temperature image;
    // humidityImage stays null and PdfExporterSi3k simply never draws it.
    if (m_chartExportBridge && (m_activePdfId == QStringLiteral("102") || m_activePdfId == QStringLiteral("212")
                                 || m_activePdfId == QStringLiteral("si3k"))) {
        auto [labels, tempValues, humidityValues] = buildChartSeries();

        // Same sensor (internal/external) buildChartSeries() just plotted -- the
        // control-range boundary lines need to match whichever sensor's data is
        // actually shown, not always the internal one. si3k has no external sensor
        // at all, so getIsExternalSensor() is meaningless for it and always false.
        const bool external = m_dataProvider && m_dataProvider->getIsExternalSensor();
        const Sensors::ReadingType tempType = external ? Sensors::TemperatureOut : Sensors::TemperatureIn;

        // Disabled control channels are encoded as 0,0 (102) or -110,-110 (212); the
        // chart renderer only knows "no range" as 0,0, so normalise both to that --
        // otherwise a disabled external sensor would draw a bogus -110 line.
        auto chartRange = [](double lower, double upper) {
            return lower == upper ? std::pair<double, double>{0.0, 0.0}
                                  : std::pair<double, double>{lower, upper};
        };

        {
            const auto range = chartRange(
                m_dataProvider ? m_dataProvider->getControlRangeLower(tempType) : 0.0,
                m_dataProvider ? m_dataProvider->getControlRangeUpper(tempType) : 0.0);
            const double tempLower = range.first;
            const double tempUpper = range.second;

            if (m_activePdfId == QStringLiteral("si3k")) {
                // si3k's own working-range constant, already shown as "Диапазон рабочих
                // температур: -30..60 °C" elsewhere in its report (pdfexportersi3k.cpp) --
                // reused here for the chart's fixed axis scale, matching how 102/212 use
                // their own fixed -40..70 scale.
                QImage tempImage = captureChartImage(QStringLiteral("temperature"), labels, tempValues, -30, 60, tempLower, tempUpper);
                m_activePdf->setChartImages(tempImage, QImage());
            } else {
                const Sensors::ReadingType humidType = external ? Sensors::HumidityOut : Sensors::HumidityIn;
                const auto humidRange = chartRange(
                    m_dataProvider ? m_dataProvider->getControlRangeLower(humidType) : 0.0,
                    m_dataProvider ? m_dataProvider->getControlRangeUpper(humidType) : 0.0);

                QImage tempImage = captureChartImage(QStringLiteral("temperature"), labels, tempValues, -40, 70, tempLower, tempUpper);
                QImage humidityImage = captureChartImage(QStringLiteral("humidity"), labels, humidityValues, 0, 100, humidRange.first, humidRange.second);
                m_activePdf->setChartImages(tempImage, humidityImage);
            }
        }
    }

    m_activePdf->createPdf();
}

std::tuple<QVariantList, QVariantList, QVariantList> ExportManager::buildChartSeries() const
{
    QVariantList labels, tempValues, humidityValues;
    if (!m_dataProvider)
        return {labels, tempValues, humidityValues};

    bool external = m_dataProvider->getIsExternalSensor();
    const auto data = m_dataProvider->getChartLogData();
    for (const auto &point : data) {
        labels.append(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(point.timestamp))
                           .toString("dd.MM.yyyy hh:mm"));
        tempValues.append(external ? point.tempCOut : point.tempCIn);
        humidityValues.append(external ? point.humidityOut : point.humidityIn);
    }
    return {labels, tempValues, humidityValues};
}

QImage ExportManager::captureChartImage(const QString &variable, const QVariantList &labels,
                                         const QVariantList &values, double rangeMin, double rangeMax,
                                         double controlLower, double controlUpper)
{
    if (!m_chartExportBridge)
        return QImage();

    QImage result;
    bool done = false;
    QEventLoop loop;

    QMetaObject::Connection conn = connect(m_chartExportBridge, &ChartExportBridge::imageReady,
        this, [&](const QString &deliveredVariable, const QImage &image) {
            if (deliveredVariable != variable)
                return;
            result = image;
            done = true;
            loop.quit();
        });

    // Safety timeout — the hidden export view's WebEngine process could fail to
    // load/respond; don't hang PDF generation forever if it does.
    QTimer::singleShot(10000, &loop, &QEventLoop::quit);

    m_chartExportBridge->requestChart(variable, labels, values, rangeMin, rangeMax, controlLower, controlUpper);
    loop.exec();

    disconnect(conn);
    if (!done)
        Logger::logWarning(QString("ExportManager: timed out waiting for '%1' chart capture").arg(variable));

    return result;
}

void ExportManager::setTableSettings(uint timeStep, bool headersOnEachPage)
{
    if (m_activeTable) {
        m_activeTable->setTableSettings(timeStep, headersOnEachPage);
    }
}

void ExportManager::setPdfSettings(bool includeInspections, bool includeTable, bool headersOnEachPage)
{
    if (m_activePdf) {
        m_activePdf->setInspectionsIncluded(includeInspections);
        m_activePdf->setTableIncluded(includeTable);
        m_activePdf->setHeaderIncluded(headersOnEachPage);
    }
}