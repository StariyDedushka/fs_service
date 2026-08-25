# Logging — directory, format, startup header, launch mode

## Log directory

Platform-conditional, in `src/utils/logging.cpp`'s `Logger::getLogger()`:

- **Windows**: `QCoreApplication::applicationDirPath() + "/logs"` — genuinely
  `<application root>/logs`. Safe because Windows installs land under
  `{localappdata}\Programs\{#MyAppName}` (`deploy/windows/fs_service.iss`), a
  user-writable directory.
- **Linux**: `QDir::homePath() + "/.fs_service/logs"` — deliberately **not**
  `applicationDirPath()`. Linux installs land under `/opt/fs_service`
  (`deploy/linux/fs-service.spec`), a shared, root-owned tree not writable by a
  normal user, and read-only entirely under AppImage. This per-user directory is the
  practical Linux equivalent of "application root" for a system-package install —
  not a workaround; forcing `/opt/fs_service/logs` to be writable would mean either
  an insecure permissions change to a shared system directory or a much larger
  deployment-layout change, both out of scope and explicitly avoided.

Both branches auto-create the directory (`QDir::mkpath()`) if missing.

## Failure handling

A directory-creation or file-sink-open failure used to throw an uncaught
`std::runtime_error`, crashing the app. Now logs a `qWarning()` and disables file
logging for the rest of the run (qDebug output still works) — a missing/unwritable
logs directory degrades gracefully instead of crashing. The failure is only
attempted once per run (a `static bool initFailed` guard), so a persistent failure
doesn't re-warn on every single log call.

## Format

Unchanged: `[%Y-%m-%d %H:%M:%S] [%l] %v` (spdlog rotating file sink, 1 MiB × 3
backups), same as before this pass. Every `Logger::logInfo/logError/logWarning` call
also still goes to `qDebug()` independently of the file sink.

## Startup header

`Logger::startSession(const QString &launchMode)` — call once, early in `main()`,
before any other `Logger::log*` call. Writes:

```
==================================================
Application start
Version: 1.0
Start time: 2026-08-23 12:30:15
Start mode: manual
==================================================
```

Version comes from `QCoreApplication::applicationVersion()` — already set by
`main.cpp` before this runs (`setApplicationVersion(APP_VERSION)`, single source of
truth in `CMakeLists.txt`'s `project(... VERSION ...)`, see `versioning.md`); no new
include-path wiring needed.

## Launch mode — explicit, not inferred

Previously there was no explicit "was this GUI process launched by the daemon"
signal — `main.cpp`'s `options["daemonlaunch"]` was inferred purely from whether
positional `device`/`port` arguments happened to be non-empty. That inference still
exists and still legitimately gates `ApplicationContext::parseOptions()`'s `m_nogui`
decision (a different concern — silent/report-only startup) — it was **not**
removed, only stopped being reused for the log header.

New, separate, explicit CLI option: `--launch-mode <daemon|manual>` (default
`"manual"`). The daemon's `ApplicationInterface::openApplication()` appends
`--launch-mode daemon` to the args list it already builds when launching the GUI —
the one concrete signal the daemon fully controls. A user launching `fs_service`
directly never passes this flag, so it defaults to `"manual"`.

## Daemon logging

`fs_service_daemon` previously had no logger at all — only scattered `qDebug()`
calls, invisible on a normal `WIN32_EXECUTABLE TRUE` Windows run (no console) and
only visible on Linux from an interactive terminal. Fixed by linking the GUI's
`utils` library (`src/utils/`, zero GUI/QML/Widgets dependency of its own) into the
daemon's `CMakeLists.txt` and reusing `Logger` as-is — no second logger
implementation. Same directory-selection logic applies identically (the daemon needs
the exact same Windows/Linux writability treatment as the GUI). The daemon's own
version comes from its own `CMakeLists.txt`'s `project(fs_service_daemon VERSION
...)`, propagated through the identical `version.h.in`/`configure_file()` pattern
already proven for the GUI (see `versioning.md`) — a second, independent single
source of truth for the daemon's own version, not shared with the GUI's (they're
different executables with different release cadences).

`Logger::startSession("daemon")` is called unconditionally with `"daemon"` — the
daemon executable has no other meaningfully different way to be started.

Lifecycle log points added (see `daemon-lifecycle.md` for the full state machine):
daemon started (+ version), polling started, device found, service program
launched/polling stopped, service program closed/polling resumed, scan finished
with no device found (`failedToConnect`).
