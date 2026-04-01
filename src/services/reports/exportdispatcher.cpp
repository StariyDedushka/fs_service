#include "exportdispatcher.h"

ExportDispatcher::ExportDispatcher(QObject* parent)
    : QObject(parent)
{
}

void ExportDispatcher::registerExporter(const QString& exporterId, AbstractExportTable* exporter)
{
    if (!exporter || exporterId.isEmpty()) {
        return;
    }

    if (!m_exporters.contains(exporterId)) {
        m_exporters[exporterId] = exporter;
        emit exporterRegistered(exporterId);
        emit availableExportersChanged();

    }
}

void ExportDispatcher::unregisterExporter(const QString& exporterId)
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

AbstractExportTable* ExportDispatcher::getExporter(const QString& exporterId)
{
    return m_exporters.value(exporterId, nullptr);
}

void ExportDispatcher::setActiveExporter(const QString& exporterId)
{
    if (m_exporters.contains(exporterId) && m_activeExporterId != exporterId) {
        m_activeExporterId = exporterId;
        m_activeExporter = m_exporters[exporterId];
        emit activeExporterChanged();
    }
    Logger::logInfo(QString("Current exporter id is %1").arg(exporterId).toStdString());
}

QStringList ExportDispatcher::availableExporters() const
{
    return m_exporters.keys();
}

AbstractExportTable* ExportDispatcher::activeExporter() const
{
    return m_activeExporter;
}

void ExportDispatcher::setActiveStorage(AbstractInfoStorage *storage) {
    m_activeStorage = storage;
    Logger::logInfo("Set a new active storage on ExportDispatcher");
}

QString ExportDispatcher::activeExporterType() const
{
    return m_activeExporterId;
}