// autostartmanager.h
#ifndef AUTOSTARTMANAGER_H
#define AUTOSTARTMANAGER_H

#include <QObject>
#include <QtQml/QtQml>
#include <QSettings>

/**
 * @brief Owns the daemon's real OS-level "launch at login" autostart entry.
 * @details Distinct from Settings::daemonGenReport/daemonGenTable/daemonLaunchGui,
 * which control what the daemon *does* once it's already running -- this class
 * controls whether the OS itself launches the daemon at all. QML only ever sees the
 * single osAutostartEnabled boolean; it has no knowledge of the Windows registry Run
 * key or the Linux XDG autostart .desktop file underneath, matching how Settings
 * already hides QSettings/config.ini details from QML. See docs/claude/autostart.md.
 */
class AutostartManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool osAutostartEnabled READ osAutostartEnabled WRITE setOsAutostartEnabled NOTIFY osAutostartEnabledChanged)

public:
    explicit AutostartManager(QObject *parent = nullptr);

    bool osAutostartEnabled() const;
    void setOsAutostartEnabled(bool enabled);

signals:
    void osAutostartEnabledChanged(bool enabled);

private:
    // Writes or removes the actual platform autostart entry -- Windows: a
    // HKCU...\Run registry value; Linux: ~/.config/autostart/fs-service-daemon.desktop.
    // Both point at the daemon via its wrapper command (fs_service_daemon / the
    // installed appfs_service_daemon.exe), never the raw unwrapped binary, so this
    // never reproduces the RPATH/missing-Qt-library bug the wrapper exists to avoid.
    void applyPlatformAutostart(bool enabled);

    static QString daemonExecutable();
    static QString guiExecutable();

    QSettings m_settings;
};

#endif // AUTOSTARTMANAGER_H
