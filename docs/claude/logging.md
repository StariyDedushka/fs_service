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

## One log file per executable

The GUI and the daemon are two separate processes that used to open the *same*
`logs.txt` — on Windows both executables live in the same install directory, and the
Linux branch resolves to the same `~/.fs_service/logs` for both. That shared file is
what produced the "user launched the app, but there is no application log" reports,
plus the half-written/interleaved lines visible in user-submitted logs.

The mechanism is spdlog's rotating sink: it opens the file in append mode, but when a
process decides the file is full it renames the `logs.txt` → `logs.1.txt` →
`logs.2.txt` chain and then **reopens `logs.txt` with truncate=true**. Each process
tracks its own `current_size_` from the moment *it* opened the file, so with two
writers:

- the daemon's ~43 000 lines/day (one line per 2-second scan) fills the 1 MiB sink in
  hours, so almost every rotation is caused by the daemon, not by the app;
- every rotation pushes the GUI's own lines out of `logs.txt` into the backups, and
  the 3-backup chain only spans a few days at that rate — the GUI's session header
  disappears even though the GUI itself wrote almost nothing;
- on Windows a rename can fail while the other process holds the file open; spdlog's
  fallback for that is exactly `reopen(true)`, i.e. truncation — this is how an entire
  GUI session could vanish;
- both processes append to the same file at the same time, so one line can be cut in
  half by the other process's write — user reports show it literally as
  `...scan finished, n[2026-10-30 09:03:47] [info] Application start`.

`Logger::setLogFile(name)` selects a bare file name inside the same log directory and
must be called before the first log call (i.e. before `startSession()`); a late call
only warns, since spdlog cannot rename an open file. The GUI never calls it and keeps
`logs.txt` unchanged; the daemon calls `Logger::setLogFile("daemon_logs.txt")` in its
own `main()`, so each process now owns a private rotating file with the same
1 MiB × 3 policy.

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
the exact same Windows/Linux writability treatment as the GUI). The daemon lives in
this repo (`daemon/`) and takes its version from the shared repo-root `VERSION` file
through the parent project's `FS_SERVICE_VERSION` (see `versioning.md`) — one version
per release, so its startup header can never disagree with the GUI's.

`Logger::startSession("daemon")` is called unconditionally with `"daemon"` — the
daemon executable has no other meaningfully different way to be started.
`Logger::setLogFile("daemon_logs.txt")` runs just before it, so the daemon's entries
go to their own file (see "One log file per executable" above).

Lifecycle log points added (see `daemon-lifecycle.md` for the full state machine):
daemon started (+ version), scan started, device found, service program
launched/polling stopped, service program closed/polling resumed.

`Daemon: scan started` is written by `SerialProtocolDispatcher::startPollTimer()` —
once per scanning session (startup, and each resume after the service program closes),
**not** once per 2-second attempt. A failed scan is deliberately not logged at all:
with no device attached that is the daemon's normal long-term state, and one line per
attempt is ~43 000 lines/day, which drowned every other entry, rotated the file about
three times a day and (while it shared `logs.txt`) erased the GUI's log. The
`Daemon: scan finished, no device found` warning users reported is gone.
