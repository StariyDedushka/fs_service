// settings.h
#ifndef SETTINGS_H
#define SETTINGS_H

#include "isettings.h"
#include <QSettings>
#include <QCoreApplication>

class Settings : public ISettings
{
    Q_OBJECT
    Q_PROPERTY(bool daemonGenReport READ daemonGenReport WRITE setDaemonGenReport NOTIFY daemonGenReportChanged)
    Q_PROPERTY(bool daemonGenTable READ daemonGenTable WRITE setDaemonGenTable NOTIFY daemonGenTableChanged)
    Q_PROPERTY(bool daemonLaunchGui READ daemonLaunchGui WRITE setDaemonLaunchGui NOTIFY daemonLaunchGuiChanged)
    Q_PROPERTY(QString companyName READ companyName WRITE setCompanyName NOTIFY companyNameChanged)
    Q_PROPERTY(QString responsiblePerson READ responsiblePerson WRITE setResponsiblePerson NOTIFY responsiblePersonChanged)
    Q_PROPERTY(QString location READ location WRITE setLocation NOTIFY locationChanged)
    // Chosen folder for generated reports (complaint R0: they used to land in a
    // "reports" folder next to the installed program on C:). Empty = not chosen yet,
    // the UI asks once on startup and ExportManager falls back to the old location.
    Q_PROPERTY(QString reportDirectory READ reportDirectory WRITE setReportDirectory NOTIFY reportDirectoryChanged)

public:
    explicit Settings(QObject *parent = nullptr);
    ~Settings() override = default;

    // ISettings interface
    QVariant value(const QString &key, const QVariant &defaultValue = {}) const override;
    void setValue(const QString &key, const QVariant &value) override;
    bool contains(const QString &key) const override;
    void sync() override;

    // Конкретные свойства (геттеры и сеттеры)
    bool daemonGenReport() const;
    void setDaemonGenReport(bool enabled);

    bool daemonGenTable() const;
    void setDaemonGenTable(bool enabled);

    bool daemonLaunchGui() const;
    void setDaemonLaunchGui(bool enabled);

    QString companyName() const;
    void setCompanyName(const QString &name);

    QString responsiblePerson() const;
    void setResponsiblePerson(const QString &person);

    QString location() const;
    void setLocation(const QString &location);

    QString reportDirectory() const;
    void setReportDirectory(const QString &directory);

signals:
    void daemonGenReportChanged(bool enabled);
    void daemonGenTableChanged(bool enabled);
    void daemonLaunchGuiChanged(bool enabled);
    void companyNameChanged(const QString &name);
    void responsiblePersonChanged(const QString &person);
    void locationChanged(const QString &location);
    void reportDirectoryChanged(const QString &directory);

private:
    QSettings m_settings;
};

#endif // SETTINGS_H