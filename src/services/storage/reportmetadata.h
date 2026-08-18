// reportmetadata.h
#ifndef REPORTMETADATA_H
#define REPORTMETADATA_H

#include <QObject>
#include <QtQml/qqmlregistration.h>

// Pure user-entered report metadata (company/location/responsible person) — zero
// device-thread involvement, not persisted (matches the pre-existing behavior this
// replaces). Originally intended to reuse Settings (src/core/application/settings.h),
// which already had orphaned companyName/location/responsiblePerson properties — but
// Settings lives in the `core` library, and `services/reports` (which needs this data
// for report generation via StorageExportAdapter) cannot depend on `core` without
// creating a circular core -> services -> reports -> core dependency. This tiny class
// lives in `services/storage` instead, which `reports` already depends on. See
// refactoring-plan.md for the full reasoning.
class ReportMetadata : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString company READ company WRITE setCompany NOTIFY companyChanged)
    Q_PROPERTY(QString location READ location WRITE setLocation NOTIFY locationChanged)
    Q_PROPERTY(QString responsible READ responsible WRITE setResponsible NOTIFY responsibleChanged)

public:
    explicit ReportMetadata(QObject *parent = nullptr) : QObject(parent) {}

    QString company() const { return m_company; }
    QString location() const { return m_location; }
    QString responsible() const { return m_responsible; }

    void setCompany(const QString &value) {
        if (m_company == value) return;
        m_company = value;
        emit companyChanged(value);
    }
    void setLocation(const QString &value) {
        if (m_location == value) return;
        m_location = value;
        emit locationChanged(value);
    }
    void setResponsible(const QString &value) {
        if (m_responsible == value) return;
        m_responsible = value;
        emit responsibleChanged(value);
    }

signals:
    void companyChanged(const QString &value);
    void locationChanged(const QString &value);
    void responsibleChanged(const QString &value);

private:
    QString m_company;
    QString m_location;
    QString m_responsible;
};

#endif // REPORTMETADATA_H
