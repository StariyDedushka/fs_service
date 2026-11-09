// settings.cpp
#include "settings.h"

Settings::Settings(QObject *parent)
    : ISettings(parent),
    m_settings(QCoreApplication::applicationDirPath() + "/config.ini", QSettings::IniFormat)
{
}

QVariant Settings::value(const QString &key, const QVariant &defaultValue) const
{
    return m_settings.value(key, defaultValue);
}

void Settings::setValue(const QString &key, const QVariant &value)
{
    if (m_settings.value(key) == value)
        return;

    m_settings.setValue(key, value);
    m_settings.sync();
    emit settingChanged(key, value);
}

bool Settings::contains(const QString &key) const
{
    return m_settings.contains(key);
}

void Settings::sync()
{
    m_settings.sync();
}

// -------------------- Конкретные свойства --------------------

bool Settings::daemonGenReport() const
{
    return value("daemon/genReport", true).toBool();
}

void Settings::setDaemonGenReport(bool enabled)
{
    if (daemonGenReport() != enabled) {
        setValue("daemon/genReport", enabled);
        emit daemonGenReportChanged(enabled);
    }
}

bool Settings::daemonGenTable() const
{
    return value("daemon/genTable", true).toBool();
}

void Settings::setDaemonGenTable(bool enabled)
{
    if (daemonGenTable() != enabled) {
        setValue("daemon/genTable", enabled);
        emit daemonGenTableChanged(enabled);
    }
}

bool Settings::daemonLaunchGui() const
{
    return value("daemon/launchGui", true).toBool();
}

void Settings::setDaemonLaunchGui(bool enabled)
{
    if (daemonLaunchGui() != enabled) {
        setValue("daemon/launchGui", enabled);
        emit daemonLaunchGuiChanged(enabled);
    }
}

QString Settings::companyName() const
{
    return value("company/name", "").toString();
}

void Settings::setCompanyName(const QString &name)
{
    if (companyName() != name) {
        setValue("company/name", name);
        emit companyNameChanged(name);
    }
}

QString Settings::responsiblePerson() const
{
    return value("company/responsible", "").toString();
}

void Settings::setResponsiblePerson(const QString &person)
{
    if (responsiblePerson() != person) {
        setValue("company/responsible", person);
        emit responsiblePersonChanged(person);
    }
}

QString Settings::location() const
{
    return value("company/location", "").toString();
}

void Settings::setLocation(const QString &location)
{
    if (this->location() != location) {
        setValue("company/location", location);
        emit locationChanged(location);
    }
}

QString Settings::reportDirectory() const
{
    return value("report/directory", "").toString();
}

void Settings::setReportDirectory(const QString &directory)
{
    if (reportDirectory() != directory) {
        setValue("report/directory", directory);
        emit reportDirectoryChanged(directory);
    }
}