// exportmanager.cpp
#include "exportmanager.h"
#include "chartexportbridge.h"
#include "logging.h"
#include <QDateTime>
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

void ExportManager::generateTable()
{
    if (m_activeTable) {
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

    // Chart capture only applies to the shared 102/212 standard report — si3k keeps
    // its own separate, working chart.png-based pipeline untouched.
    if (m_chartExportBridge && (m_activePdfId == QStringLiteral("102") || m_activePdfId == QStringLiteral("212"))) {
        auto [labels, tempValues, humidityValues] = buildChartSeries();
        QImage tempImage = captureChartImage(QStringLiteral("temperature"), labels, tempValues, -40, 70);
        QImage humidityImage = captureChartImage(QStringLiteral("humidity"), labels, humidityValues, 0, 100);
        m_activePdf->setChartImages(tempImage, humidityImage);
    }

    m_activePdf->createPdf();
}

std::tuple<QVariantList, QVariantList, QVariantList> ExportManager::buildChartSeries() const
{
    QVariantList labels, tempValues, humidityValues;
    if (!m_dataProvider)
        return {labels, tempValues, humidityValues};

    bool external = m_dataProvider->getIsExternalSensor();
    const auto data = m_dataProvider->getLogData();
    for (const auto &point : data) {
        labels.append(QDateTime::fromSecsSinceEpoch(static_cast<qint64>(point.timestamp))
                           .toString("dd.MM.yyyy hh:mm"));
        tempValues.append(external ? point.tempCOut : point.tempCIn);
        humidityValues.append(external ? point.humidityOut : point.humidityIn);
    }
    return {labels, tempValues, humidityValues};
}

QImage ExportManager::captureChartImage(const QString &variable, const QVariantList &labels,
                                         const QVariantList &values, double rangeMin, double rangeMax)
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

    m_chartExportBridge->requestChart(variable, labels, values, rangeMin, rangeMax);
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