#ifndef EXPORTERPROXY_H
#define EXPORTERPROXY_H

#include "abstractexporttable.h"
#include "logging.h"

// serialsignalproxy.h
class ExporterSignalProxy : public QObject {
    Q_OBJECT
    QML_ELEMENT
public:
    explicit ExporterSignalProxy(QObject* parent = nullptr) : QObject(parent) {}
    void connectTo(AbstractExportTable* exporter) {
        if (m_current)
            disconnect(m_current, nullptr, this, nullptr);
        m_current = exporter;
        if (!exporter) return;
        connect(exporter, &AbstractExportTable::generationError,
                this, &ExporterSignalProxy::generationError);
        connect(exporter, &AbstractExportTable::tableGenerated,
                this, &ExporterSignalProxy::tableGenerated);
    }

signals:
    void generationError();
    void tableGenerated();

private:
    AbstractExportTable* m_current = nullptr;
};

#endif
