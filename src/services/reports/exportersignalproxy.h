#ifndef EXPORTERPROXY_H
#define EXPORTERPROXY_H

#include "abstractexporttable.h"
#include "abstractpdfexporter.h"
#include "logging.h"

// serialsignalproxy.h
class ExporterSignalProxy : public QObject {
    Q_OBJECT
    QML_ELEMENT
public:
    explicit ExporterSignalProxy(QObject* parent = nullptr) : QObject(parent) {}
    void connectTo(AbstractExportTable* exporter) {
        if (m_currentTable)
            disconnect(m_currentTable, nullptr, this, nullptr);
        m_currentTable = exporter;
        if (!exporter) return;
        connect(exporter, &AbstractExportTable::generationError,
                this, &ExporterSignalProxy::generationError);
        connect(exporter, &AbstractExportTable::generated,
                this, &ExporterSignalProxy::generated);
    }

    void connectTo(AbstractPdfExporter* exporter) {
        if (m_currentPdf)
            disconnect(m_currentPdf, nullptr, this, nullptr);
        m_currentPdf = exporter;
        if (!exporter) return;
        connect(exporter, &AbstractPdfExporter::generationError,
                this, &ExporterSignalProxy::generationError);
        connect(exporter, &AbstractPdfExporter::generated,
                this, &ExporterSignalProxy::generated);
    }

signals:
    void generationError();
    void generated();

private:
    AbstractPdfExporter* m_currentPdf = nullptr;
    AbstractExportTable* m_currentTable = nullptr;
};

#endif
