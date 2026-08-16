// exportersignalproxy.h
#ifndef EXPORTERSIGNALPROXY_H
#define EXPORTERSIGNALPROXY_H

#include <QObject>
#include <QtQml/qqmlregistration.h>

class ExporterSignalProxy : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit ExporterSignalProxy(QObject *parent = nullptr) : QObject(parent) {}

    void connectTo(QObject *exporter)
    {
        if (m_current) disconnect(m_current, nullptr, this, nullptr);
        m_current = exporter;
        if (!exporter) return;
        connect(exporter, SIGNAL(generated()), this, SIGNAL(generated()));
        connect(exporter, SIGNAL(generationError()), this, SIGNAL(generationError()));
    }

signals:
    void generated();
    void generationError();

private:
    QObject *m_current = nullptr;
};

#endif