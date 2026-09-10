// autostartmanager.cpp
#include "autostartmanager.h"
#include "logging.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTextStream>

namespace {
constexpr auto kSettingsKey = "autostart/osEnabled";
}

AutostartManager::AutostartManager(QObject *parent)
    : QObject(parent)
    // Same physical settings file as Settings (config.ini next to the executable) --
    // a separate QSettings instance to the same file is fine (each syncs its own
    // writes), kept as its own class since this one's job (OS-level side effects) is
    // a genuinely different concern from Settings' plain key/value storage.
    , m_settings(QCoreApplication::applicationDirPath() + "/config.ini", QSettings::IniFormat)
{
    if (!m_settings.contains(kSettingsKey)) {
        // Persist the default immediately, rather than leaving it implicit --
        // QML's initial `checked: Autostart.osAutostartEnabled` binding evaluation
        // also fires onCheckedChanged (assignment, not just change), which calls
        // setOsAutostartEnabled() right back; if the value weren't already
        // persisted by then, that setter's own "did this actually change" guard
        // (below) would see no persisted value yet and go through, emitting
        // osAutostartEnabledChanged and re-triggering the binding -- a one-round
        // but real QML binding-loop warning. Persisting here first means the
        // setter's guard already sees the matching value and short-circuits.
        m_settings.setValue(kSettingsKey, true);
        m_settings.sync();
        Logger::logInfo("Autostart: first run, defaulting osAutostartEnabled to true");
    }
    // Reconcile on every launch, not just when the value changes via the UI: the
    // persisted preference and the real OS entry can drift apart (the user removed
    // it by hand via Task Manager/a system autostart-manager tool, a machine
    // restore, etc.) -- re-applying here is what makes "checkbox checked" and
    // "OS autostart actually configured" stay genuinely in sync, not just at the
    // moment the checkbox was last toggled.
    applyPlatformAutostart(osAutostartEnabled());
}

bool AutostartManager::osAutostartEnabled() const
{
    return m_settings.value(kSettingsKey, true).toBool();
}

void AutostartManager::setOsAutostartEnabled(bool enabled)
{
    // Value-only comparison (matches Settings::setDaemonGenReport() etc.'s existing
    // pattern) -- not gated on "already persisted", which would let QML's own
    // initial binding-evaluation writeback through unguarded. See the constructor.
    if (osAutostartEnabled() == enabled)
        return;

    m_settings.setValue(kSettingsKey, enabled);
    m_settings.sync();
    applyPlatformAutostart(enabled);
    emit osAutostartEnabledChanged(enabled);
}

QString AutostartManager::guiExecutable()
{
    // The currently-running process's own exe path -- resolves correctly regardless
    // of the versioned filename (fs_service-<version>.exe on Windows, see
    // CMakeLists.txt's OUTPUT_NAME), no hardcoded name to keep in sync.
    return QCoreApplication::applicationFilePath();
}

QString AutostartManager::daemonExecutable()
{
#ifdef Q_OS_WIN
    // Staged next to the GUI exe by build_installer.ps1 -- not versioned like the
    // GUI exe, so this name is stable.
    return QCoreApplication::applicationDirPath() + "/appfs_service_daemon.exe";
#else
    // Bare command name, resolved via PATH -- this is the installed wrapper
    // (/usr/bin/fs_service_daemon), never the raw /opt/fs_service/bin binary. See
    // fs_service_daemon's CMakeLists.txt for why launching the raw binary directly
    // (bypassing the wrapper's LD_LIBRARY_PATH) used to fail with missing Qt
    // libraries -- the RPATH fix there makes the raw binary safe too now, but there
    // is still no reason for a new code path to rely on that instead of the wrapper.
    return QStringLiteral("fs_service_daemon");
#endif
}

void AutostartManager::applyPlatformAutostart(bool enabled)
{
#ifdef Q_OS_WIN
    QSettings runKey(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
        QSettings::NativeFormat);
    if (enabled) {
        const QString command = QString("\"%1\" --execpath \"%2\"")
                                     .arg(QDir::toNativeSeparators(daemonExecutable()),
                                          QDir::toNativeSeparators(guiExecutable()));
        runKey.setValue("FSServiceDaemon", command);
        Logger::logInfo("Autostart: wrote HKCU Run key FSServiceDaemon = " + command);
    } else {
        runKey.remove("FSServiceDaemon");
        Logger::logInfo("Autostart: removed HKCU Run key FSServiceDaemon");
    }
#else
    const QString autostartDir = QDir::homePath() + "/.config/autostart";
    const QString desktopFilePath = autostartDir + "/fs-service-daemon.desktop";
    if (enabled) {
        QDir().mkpath(autostartDir);
        QFile file(desktopFilePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            QTextStream out(&file);
            out << "[Desktop Entry]\n"
                << "Type=Application\n"
                << "Name=FS Service Daemon\n"
                << "Comment=Watches for TMFC devices and launches FS Service automatically\n"
                // Bare command name (not a hardcoded absolute path) -- resolved via
                // PATH by QProcess::startDetached() when the daemon actually launches
                // it (applicationinterface.cpp), exactly like daemonExecutable()
                // itself just below is a bare "fs_service_daemon" for the same
                // reason. A previous version hardcoded "/usr/bin/fs_service" here,
                // which is simply wrong on any install where the wrapper doesn't
                // happen to land in /usr/bin (confirmed on this machine: the real
                // installed wrapper is /usr/local/bin/fs_service) -- the daemon would
                // detect a device but silently fail to open the app, since
                // QProcess::startDetached() on a nonexistent absolute path just
                // returns false with no visible error.
                << "Exec=" << daemonExecutable() << " --execpath fs_service\n"
                << "X-GNOME-Autostart-enabled=true\n"
                << "NoDisplay=true\n";
            Logger::logInfo("Autostart: wrote " + desktopFilePath);
        } else {
            Logger::logError("Autostart: failed to write " + desktopFilePath);
        }
    } else {
        if (QFile::exists(desktopFilePath)) {
            QFile::remove(desktopFilePath);
            Logger::logInfo("Autostart: removed " + desktopFilePath);
        }
    }
#endif
}
