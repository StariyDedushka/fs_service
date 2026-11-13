# Daemon lifecycle — polling vs. service-program ownership

## The bug

The daemon didn't just stop polling once a device was found — it quit entirely:

```cpp
QObject::connect(&dispatcher, &SerialProtocolDispatcher::deviceFound, [&](...) {
    interface.openApplication(noGui, execPath, device, port);
    dispatcher.stopPollTimer();
    QCoreApplication::quit();   // the whole process exits
});
```

Even setting aside the `quit()`, resuming would have been impossible anyway:
`ApplicationInterface::openApplication()` used `QProcess::startDetached()`, a static
call returning no process handle and no `finished()` signal — nothing could have
told the daemon when the GUI closed even if the daemon process itself had stayed
alive.

## The fix — two states, PID-based liveness polling

```
ApplicationInterface::ServiceProgramState
    NotRunning  -- daemon polls ports (SerialProtocolDispatcher's own poll timer)
    Running     -- daemon does not poll; service program owns the serial port
```

`main.cpp` no longer calls `QCoreApplication::quit()` — the daemon simply keeps
running. `ApplicationInterface::openApplication()` still launches the GUI via
`QProcess::startDetached()` (unchanged — fully independent processes), but now also
captures the launched PID and starts a lightweight 2-second `QTimer` that polls
whether that PID is still alive. Once it isn't, `serviceProgramClosed()` fires,
`main.cpp` calls `dispatcher.startPollTimer()`, and polling resumes — cyclable
indefinitely (poll → found → launch → stop → close → resume → poll → ...), not just
once.

### Why not a tracked, non-detached `QProcess`

A tracked `QProcess` (owned by `ApplicationInterface`, launched via `QProcess::start()`,
watching its `finished()` signal) was the first design considered — rejected on
review. Qt's `QProcess` destructor kills a still-running child if the `QProcess`
object is destroyed while the child is running. Since the daemon is meant to run
unattended and could itself be killed/restarted/crash independently of the GUI,
owning the GUI as a non-detached child would tie the GUI's lifetime to the daemon's
— exactly the opposite of the requirement that the daemon must never become a hard
dependency for the GUI to keep running. The PID-poll approach keeps both processes
fully independent, same as before this fix, while still letting the daemon detect
closure.

### Platform abstraction

The Windows/Linux difference lives in exactly one place,
`ApplicationInterface::isProcessRunning(qint64 pid)`:
- Windows: `OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, ...)` +
  `GetExitCodeProcess()` checking `STILL_ACTIVE`.
- Linux/POSIX: `kill(pid, 0)` — the standard existence check that sends no signal
  (`ESRCH` means gone; anything else, including `EPERM`, means still running).

Everything else — `ApplicationInterface`'s public API, `main.cpp`'s wiring — is
platform-agnostic. Verified on this machine (Linux) with a standalone test harness:
launched a short-lived dummy process in place of the real GUI exe and confirmed
`serviceProgramStarted()`/`serviceProgramClosed()` fire correctly across three
consecutive cycles. The Windows branch of `isProcessRunning()` is unverified here
(no Windows machine) but uses the standard, documented Win32 pattern for this check.

## Existing GUI / second instance (13.11.2026)

The daemon used to launch its GUI unconditionally on `deviceFound`. If the user had
already opened the program manually, the second instance aborted inside
`Qt6WebEngineCore.dll` (exception `0x80000003` — two instances sharing the default
WebEngine profile), the daemon saw the PID disappear ~2 s later and launched again:
four crashes in a row, no window/table ever stayed open ("device connected, no
tables/data").

Two independent guards now prevent this:

1. **GUI single instance** — `src/core/main.cpp` takes a `QLockFile` in the temp
   directory **before** `QtWebEngineQuick::initialize()`; a second launch exits
   cleanly (code 0) without touching WebEngine.
2. **Daemon existing-process check** — `ApplicationInterface::isServiceProgramRunning()`
   scans the process list (Toolhelp on Windows, `/proc` on Linux) for
   `fs_service-*.exe`. If found, no second process is started; the daemon watches the
   existing one and resumes polling when it closes. A failed `startDetached()` now
   returns `false`, so polling continues instead of stopping with no GUI.

Two further gaps found during the same investigation:

- the forced-open (daemon hand-off) path only opened the port, unlike the auto-search
  path which calls `updateAllData()` — so logs were never downloaded automatically.
  `SerialManager::setPortOpen()` now calls `updateAllData()` after announcing the
  device;
- SI-3K's per-slot range table and violation counters are separate EEPROM reads.
  `MainPage.qml` now calls `Si3kTableGateway.preloadTableData()` and
  `readViolationCounters()` on `onDeviceFound`, instead of waiting for the user to
  press "Прочитать".

Installer note: `taskkill /IM fs_service-*.exe` does **not** support wildcards
("process not found"), so an upgrade with an older GUI open aborted with exit code 5.
`fs_service.iss` now enumerates matching processes via PowerShell and stops them
before `[InstallDelete]`/`[Files]`.

## Serial port ownership

| State | Daemon | Service program | Port |
|---|---|---|---|
| No device found yet | polling | not running | daemon (opens/closes per scan) |
| Device found → launching | `Running`, watch timer started | starting | daemon already closed it (`closeSerialPort()` runs before `deviceFound` is emitted) |
| Service program running | `Running`, polling stopped, watch timer polling the PID | active, owns the port via its own `SerialManager`/`SerialProtocolDispatcher` | service program |
| Service program closes | next poll tick detects PID gone → `NotRunning` | exited | released (GUI's existing shutdown path, unchanged) |
| → resumes | `NotRunning`, polling resumed | not running | daemon |

Port ownership at handoff was already correct and needed no fix — the daemon's
`SerialManager::autoSearchComPorts()` explicitly closes its own port right after
`emit deviceFound(...)`, before `main.cpp`'s lambda launches the GUI. The bug was
purely "the daemon disappears and never comes back," not port contention.

## Daemon logging (see `logging.md`)

Every real transition is logged: daemon started + version, scan started, device
found + launching, polling stopped, service program closed + polling resumed.

An individual scan that finds nothing is deliberately **not** logged: with no device
attached that is the daemon's normal idle state, and one line per 2-second attempt is
~43 000 lines/day (see `logging.md` for how that also used to erase the GUI's log).
`Daemon: scan started` marks the start of each scanning session instead, from
`SerialProtocolDispatcher::startPollTimer()`.
