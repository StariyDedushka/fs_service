#include "pdfexporterdispatcher.h"

PdfExporterDispatcher::PdfExporterDispatcher(QObject* parent)
    : QObject(parent)
{
}


void PdfExporterDispatcher::registerExporter(const QString& exporterId, AbstractPdfExporter* exporter)
{
    if (!exporter || exporterId.isEmpty()) {
        return;
    }

    if (!m_exporters.contains(exporterId)) {
        m_exporters[exporterId] = exporter;
        emit exporterRegistered(exporterId);
        emit availableExportersChanged();

    }
    // if(connect(this, &PdfExporterDispatcher::activeStorageChanged,
    //             exporter, &AbstractPdfExporter::onStorageChanged)) {
    //     Logger::logInfo("Succesfully connected the exporter dispatcher to a registed exporter");
    // } else {
    //     Logger::logError("Couldn't connect the exporter dispatcher to a registered exporter");
    // }
}

void PdfExporterDispatcher::unregisterExporter(const QString& exporterId)
{
    if (m_exporters.contains(exporterId)) {
        // Если удаляется активный менеджер, выбираем другой
        if (m_activeExporterId == exporterId) {
            m_activeExporter = nullptr;
            m_activeExporterId.clear();

            // Выбираем первый доступный менеджер
            if (!m_exporters.isEmpty()) {
                auto it = m_exporters.begin();
                if (it.key() != exporterId) {
                    setActiveExporter(it.key());
                } else if (m_exporters.size() > 1) {
                    ++it;
                    setActiveExporter(it.key());
                }
            }
        }

        m_exporters.remove(exporterId);
        emit exporterUnregistered(exporterId);
        emit availableExportersChanged();

        // Если больше нет менеджеров
        if (m_exporters.isEmpty()) {
            emit activeExporterChanged();
        }
    }
}

AbstractPdfExporter* PdfExporterDispatcher::getExporter(const QString& exporterId)
{
    return m_exporters.value(exporterId, nullptr);
}

void PdfExporterDispatcher::setActiveExporter(const QString& exporterId)
{
    if (m_exporters.contains(exporterId) && m_activeExporterId != exporterId) {
        m_activeExporterId = exporterId;
        m_activeExporter = m_exporters[exporterId];
        emit activeExporterChanged();
    }
    Logger::logInfo(QString("Current exporter id is %1").arg(exporterId).toStdString());
}

QStringList PdfExporterDispatcher::availableExporters() const
{
    return m_exporters.keys();
}

AbstractPdfExporter* PdfExporterDispatcher::activeExporter() const
{
    return m_activeExporter;
}

QString PdfExporterDispatcher::activeExporterType() const
{
    return m_activeExporterId;
}