// exportmanager.cpp
#include "exportmanager.h"
#include "logging.h"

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
    if (m_activePdf) {
        m_activePdf->createPdf();
    } else {
        emit generationError("No active PDF exporter");
    }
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