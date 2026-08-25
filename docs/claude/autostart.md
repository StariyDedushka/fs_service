# Autostart — two distinct, unrelated features sharing one tab

"Автозапуск" in this codebase covers two genuinely different things, both under the
same "Автозапуск" tab (`DaemonReportSettingsForm.qml`, reached via `DaemonPage.qml`):

## 1. Daemon-behavior settings (`Settings` — existing, defaults changed)

Control what the already-running `fs_service_daemon` *does* once it detects a device:
`daemonGenReport`, `daemonGenTable`, `daemonLaunchGui` (`settings.h/.cpp`,
`QSettings`-backed, `config.ini`). Defaults changed from `false` to `true` — only
affects a fresh install/first run; any already-persisted value is unaffected.

## 2. OS-level autostart (`AutostartManager` — new)

Controls whether the **OS itself launches the daemon at login/boot at all** — did not
exist anywhere in the codebase before this work (confirmed: no Windows registry `Run`
key, no Linux `~/.config/autostart/*.desktop`, no systemd unit, for either binary).

`src/core/application/autostartmanager.h/.cpp`, registered as its own QML singleton
(`Autostart`, under the `fs_service.Storage` module — same as `Settings`), exposing a
single `Q_PROPERTY(bool osAutostartEnabled)`. QML never sees a registry key or
`.desktop` path — same information-hiding as `Settings` already does for
`config.ini`.

### Ownership and lifecycle

Constructed in `ApplicationContext::initSettings()`, parented to `ApplicationContext`,
main thread — this is plain file/registry I/O, not serial work, so no worker thread
involvement. On construction, it **reconciles**: reads the persisted preference
(`autostart/osEnabled` in `config.ini`, defaulting to `true` on first run) and
re-applies the real OS-level entry to match, every launch — not only when the value
changes via the checkbox. This is what makes "checkbox checked" and "OS autostart
actually configured" stay genuinely in sync even if something external (the user via
Task Manager, a system autostart-manager tool, a machine restore) drifted the real
entry away from the last-known preference.

### Windows

`QSettings("HKEY_CURRENT_USER\...\CurrentVersion\Run", QSettings::NativeFormat)` —
Qt's own built-in native-registry backend, not a new WinAPI dependency. Per-user key,
no admin rights needed (matches this app's existing per-user `%LocalAppData%`
install). Value: `"<appfs_service_daemon.exe path>" --execpath "<fs_service.exe path>"`,
both resolved at runtime (`QCoreApplication::applicationDirPath()` /
`applicationFilePath()`) rather than hardcoded, so the GUI's versioned exe name
(`versioning.md`) never needs to be kept in sync here separately.
**Unverified in this environment** — no Windows machine available.

### Linux

Writes/removes `~/.config/autostart/fs-service-daemon.desktop` (XDG Desktop
Application Autostart Specification), `Exec=fs_service_daemon --execpath
/usr/bin/fs_service` — the **wrapper command name**, on `PATH` after install, never
the raw `/opt/fs_service/bin/appfs_service_daemon` path. This is why the new feature
never reproduces the RPATH/"missing Qt library" bug (`deployment.md`) through a new
code path. Verified end-to-end on this machine: file created with the exact expected
content on first run, removed on disable, passes `desktop-file-validate`.

### Why a separate class instead of extending `Settings`

`Settings` is a thin `QSettings` key/value wrapper — no OS-level side effects.
`AutostartManager` writes to the registry / filesystem outside `config.ini` on every
launch and on every toggle; keeping that as its own class keeps `Settings`'s existing
contract (pure config storage) unchanged.
