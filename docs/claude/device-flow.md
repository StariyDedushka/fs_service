# Device Connection & Configuration Flow

Scope: `src/services/serial/*`, `src/ui/qml/DevicePage.qml`, `src/ui/qml/DaemonPage.qml`,
`src/ui/qml/MainPage.qml` (connect UI actually lives here, not DevicePage), `src/core/main.cpp`,
`src/core/application/applicationcontext.*`, `src/core/application/daemoncore.*`.

---

## SerialManager (`src/services/serial/serialmanager.h/.cpp`)
- responsibility: owns the actual `QSerialPort`, runs on a dedicated `QThread` (see `ApplicationContext::initSerialManager`). Does raw I/O (write commands, read/parse responses) by delegating byte-level encoding/decoding to the active `AbstractSerialProtocol`. Also owns `UnifiedInfoStorage` writes (device values land in storage after each read).
- lifecycle: `initComPort()` creates the `QSerialPort` (9600-8N2, no flow control) — must run on the manager's own thread (guards with `QMetaObject::invokeMethod` if called cross-thread). `autoSearchComPorts()` iterates all `QSerialPortInfo::availablePorts()`, opens each, calls `identifyDevice()` (handshake), and on success emits `deviceFound(type, port)`; on exhausting all ports emits `failedToConnect()`. `setPortOpen(const QString& port)` force-opens a **known** port name without probing/handshake — this is the daemon-handoff path (protocol must already be set) and unconditionally emits `deviceFound`. `manualPortConnect()` opens the port already set via `setPortName` externally then identifies + calls `updateAllData()`. `closeSerialPort()` resets baud, clears buffers, closes, emits `disconnected()`.
- protocol swap: `setProtocol(std::unique_ptr<AbstractSerialProtocol>)` / `protocol()` / `type()` (delegates to `m_protocol->type()`, empty string if none set). No protocol → almost all public slots early-return.
- key signals: `deviceFound(QString type, QString port)`, `disconnected()`, `failedToConnect()`, `readingStarted()/readingFinished()`, `logsReadStarted()/logsReadFinished()`, `logDataReady(ProcessedLogBatch)`, per-field `*ReadFinished` signals (`dateTimeReadFinished`, `firmwareVersionReadFinished(QString)`, `serialNumberReadFinished(QString)`, `timezoneReadFinished`, `intervalReadFinished`, `startDelayReadFinished`, `inspectionDatesReadFinished`, `controlRangeReadFinished(Sensors::ReadingType, int lower, int upper)`, `allControlRangesReadFinished`). No generic `error(...)` signal — errors are logged only (`handlePortError` is a stub, all branches commented out).
- read slots: `readDateTimeFromDevice`, `readFirmwareVersion`, `readSerialNumber`, `readLogs`, `readControlRange` (dispatches to `readControlFlags` or `readControlRanges` depending on `supportsControlFlags()/supportsControlRanges()`), `readTimezone`, `readMeasureInterval`, `readStartDelay`, `readInspectionDate`, `readDeviceState`, `readTempHumid`, `updateAllData()` (calls nearly all of the above in sequence, wrapped in `readingStarted`/`readingFinished`).
- write slots (the "apply configuration" surface): `writeDateTime()`, `writeControlRange()` (pulls current values out of `UnifiedInfoStorage` per sensor type, builds one combined command via `buildWriteControlSettingsCommand`), `writeMeasureInterval()`, `writeStartDelay()`, `writeInspectionDate()`, and the aggregate **`writeAllSettings()`** which just calls `writeDateTime(); writeControlRange(); writeMeasureInterval(); writeStartDelay(); writeInspectionDate();` in sequence — no read-back/verify, no error propagation, no per-step signal (no `settingsWritten`/`configurationApplied` signal exists anywhere).
- poll timer: after `deviceFound`, an internal `QTimer` (8s) periodically calls `readTempHumid`, `readDateTimeFromDevice`, `pollPorts` (which calls `readDeviceState`); it's paused during `readingStarted`/`readingFinished` and stopped on `disconnected`.
- QML exposure: not registered directly; reached only via `SerialProtocolDispatcher::manager()` (`SerialDispatcher.manager` in QML). `DevicePage.qml` calls `SerialDispatcher.manager.writeAllSettings()` **directly**, bypassing the dispatcher's `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` wrapping pattern used everywhere else for cross-thread calls into the manager — worth checking during wizard design since this is a straight cross-thread call.
- consumers: `SerialProtocolDispatcher` (owns/wraps it), `Si3kRangeTableHandler` (uses `manager->protocol()` and `manager->requestData()` directly), `ApplicationContext` (creates it, moves it to `m_serialThread`).

## Baud-rate switching bug — found and fixed (2026-08-17)

**Symptom (user report):** device not re-detected after a log download; subsequent
`autoSearchComPorts()`/handshake attempts fail until app restart.

**Root cause:** `SerialManager::readLogs()` (`serialmanager.cpp`) temporarily switches
the link to 115200 for the bulk log transfer (`setHighBaudRate()`), then must switch
back to the standard 9600 used for everything else (`resetSpeed()`). Two bugs combined
to leave the PC-side `QSerialPort` stuck at 115200 after a session:
1. `resetSpeed()` only called `m_serialPort->setBaudRate(9600)` inside the branch where
   the device's ack to the "reset baud" command parsed as valid. If that ack was empty
   or didn't parse (plausible right after a baud change on real hardware — exactly the
   kind of link hiccup this transition invites), the function returned having changed
   *nothing* on the PC side, leaving it configured for 115200.
2. `readLogs()`'s early-return path (log data command timed out / came back empty) never
   called `resetSpeed()` at all — so a failed download left the link high with zero
   recovery attempt, whereas the success path did call it (comment: "CRITICAL: without
   this a deadlock is possible", i.e. this exact class of bug was already known to be
   dangerous, just not fully covered).

Because `SerialManager::initComPort()` constructs the `QSerialPort` **once** and never
re-applies `setBaudRate(9600)` afterward (guarded by `if (m_serialPort) return;`), a
stuck-at-115200 PC-side port stays stuck for the rest of the process's life —
`autoSearchComPorts()` reopens the *same* port object on every retry, always at whatever
baud it was last left at. This matches "not detected again" precisely: 9600 is the
standard speed for the handshake/everything-else per the device protocol, so a port
stuck at 115200 can never complete a fresh handshake again.

**Fix (part 1):** `resetSpeed()` now unconditionally forces `m_serialPort->setBaudRate(9600)`
as its last step regardless of whether the device's ack was received/valid (with a short
settle delay, mirroring `setHighBaudRate()`'s existing pattern) — 9600 is the safe/
standard state to resync to either way. `readLogs()` now also calls `resetSpeed()` on
its empty-response early return, so a failed download no longer leaves the link stuck
high.

**Fix (part 2, found via a real-hardware test log the user provided after part 1):** the
log showed the part-1 fallback correctly engaging, and the *first* reconnect after it
succeeded — but a second occurrence logged `"...rejected, forcing PC port back to 9600
anyway"` followed by a longer run of total failures. Root cause: `Protocol102`/
`Protocol212::parseBaudRateResponse()` checks the response for byte `230` — but that's
the command byte from `buildSetBaudRateCommand()` (used to negotiate *up* to 115200).
`resetSpeed()` sends `buildResetBaudRateCommand()`, which uses a **different** command
byte (`0x3C`). `SerialManager::resetSpeed()` was calling the same `parseBaudRateResponse()`
for both cases, so a reset ack could essentially never be recognized as valid — even
when the device genuinely processed the reset correctly, it would still log as
"rejected". Fixed by adding a separate `parseResetBaudRateResponse()` virtual (checks for
`0x3C` instead of `230`) to `AbstractSerialProtocol`/`Protocol102`/`Protocol212`
(`ProtocolSi3k` doesn't support baud switching at all — its baud-related methods already
return empty/false, unaffected, same pattern followed for the new method) and switching
`resetSpeed()` to call it. `setHighBaudRate()`'s own call to `parseBaudRateResponse()`
(byte 230, for the *set* command) was already correct and left untouched.

No protocol/command-format changes in either fix — both are read-side response-parsing
and PC-side state-resync corrections around the existing 9600↔115200 negotiation.

**Not fully explained:** the tail of the same log shows a longer cluster of total
connect failures across all three protocols, after which the device was never found
again for the rest of that session. This could not be reproduced or diagnosed further in
this environment (no hardware access) — it may be a physical disconnect during the
user's test, or a remaining issue. If it recurs after this fix, capture a fresh log
around that point specifically.

## AbstractSerialProtocol (`src/services/serial/abstractserialprotocol.h`)
- responsibility: pure interface (all-virtual except two helper protected methods) each protocol implements to encode/decode the byte-level command format for one device family. `SerialManager` only ever talks to `AbstractSerialProtocol*`, never a concrete protocol (except `Si3kRangeTableHandler`, which `dynamic_cast`s to `ProtocolSi3k*`).
- method groups (by responsibility, not exhaustive signatures — see file for exact types):
  - basic: `buildCommand(cmd,d1,d2)`, `parseForError(data)`
  - handshake/identify: `getHandshakeCommand()`, `buildHandshakeCommand()`, `isValidHandshakeResponse()`, `parseDeviceType()`
  - date/time: `encodeDateTime`/`decodeDateTime`, `getReadDateTimeCommand`, `getWriteDateTimeCommand`, `getApplyDateTimeCommand` (si3k only: a distinct "commit" command, 51; 102/212 have no separate apply step, `0x00`), `buildSetDateTimeCommands(dt)`
  - device state: `getStateCommand`/`getPreStateCommand`, `buildReadStateCommand`/`buildReadPreStateCommand`, `parseDeviceState`/`parseDevicePrevState`
  - raw EEPROM: `buildReadEepromCommand(addr)`, `buildWriteEepromCommand(value, addr)`
  - logs: `buildReadLogsCommand`, `buildReadLogSizeCommand`, `parseLogs(raw, interval)`, `parseLogSize`, `parseLogStartEndTime`, `integratedControlRange()` (true only for 102 — control range is embedded in the log block itself)
  - settings persistence: `buildSaveSettingsCommand()`, `getSaveSettingsCommand()`
  - inspections: `buildReadInspectionCommand/Size`, `buildWriteInspectionCommand(shift)`, `parseInspectionDateTime`, `parseInspectionSize`
  - firmware / serial number: `buildReadFirmwareCommand`, `parseFirmwareVersion`; `buildReadSerialNumberCommand`, `parseSerialNumber`
  - timezone: EEPROM start/length + `parseTimezone`/`encodeTimezone`
  - **control range (the core "setup" data)**: `buildControlRangeReadCommand()`, `parseControlRange(type, data)`, `buildControlRangeCommands(lower, upper, shift)`, and the aggregate write **`buildWriteControlSettingsCommand(std::map<Sensors::ReadingType, std::pair<int,int>> ranges)`** — this is what `SerialManager::writeControlRange()` calls.
  - control flags (channel enable bits, used by 102 instead of numeric ranges): `parseControlFlags`, `buildSetControlFlagsCommand(flags)`; capability probes `supportsControlFlags()` / `supportsControlRanges()` / `hasControlRange(Sensors::ReadingType)` let `SerialManager` branch per-protocol without `dynamic_cast`.
  - measure interval / start delay: `buildReadMeasureIntervalCommand`, `buildReadStartDelayCommand`, `getMeasureIntervalEeprom`, `getStartDelayEeprom` (there is no `buildWriteMeasureIntervalCommand` — writes go through the generic `buildWriteEepromCommand` using these addresses, see `SerialManager::writeMeasureInterval/writeStartDelay`)
  - baud rate negotiation: `buildSetBaudRateCommand(baud)`, `buildResetBaudRateCommand()`, `parseBaudRateResponse()`
  - range table (si3k only, default impls return empty/0 for 102/212): `getRangeTableTempStart/TimeStart/TypeAddr/Count`, `buildReadRangeTableTemps/Times/TypeCommand`, `parseRangeTable`, `buildWriteRangeTableCommand`
  - violation counters (si3k only, default impls return empty/0): `buildReadViolationCountersCommand`, `buildReadTotalTimeCommand`, `parseViolationCounters`
- QML exposure: none directly (not `QML_ELEMENT`).
- consumers: `Protocol102`, `Protocol212`, `ProtocolSi3k`; consumed by `SerialManager` and `Si3kRangeTableHandler`.

## Protocol102 (`src/services/serial/protocol102.h/.cpp`)
- device type string: `"102"`.
- represents the 102-series TMFC device. Handshake cmd `0x15`, state cmd `0x00`.
- control config surface: `buildControlRangeReadCommand()`, `parseControlRange()`, `buildControlRangeCommands(lower, upper, shift)`, `buildWriteControlSettingsCommand(ranges)`; also `getControlFlagsEeprom()/getControlFlagsEepromLength()`, `parseControlFlags()`, `buildSetControlFlagsCommand(flags)` — 102 is the protocol driving the recent "control ranges can now be read" fix (git log). `supportsControlFlags()`/`supportsControlRanges()`/`hasControlRange(type)` report which of the two mechanisms apply. `integratedControlRange() == true` — control range values are embedded in the log payload, not a separate read.
- other config writes available: `buildWriteEepromCommand` (generic), `buildSetDateTimeCommands`, `buildWriteInspectionCommand(shift)`, `buildSaveSettingsCommand()` (cmd `0x40` — explicit "commit to EEPROM" style command), `buildSetBaudRateCommand`/`buildResetBaudRateCommand`.
- no timezone support (`getTimezoneEepromLength() == 0`).

## Protocol212 (`src/services/serial/protocol212.h/.cpp`)
- device type string: `"212"`.
- represents the 212-series device (dual internal/external sensors — see `DevicePage.qml`'s `externalSensorBar` tab, only visible for `"212"`).
- control config surface: same shape as 102 — `buildControlRangeReadCommand`, `parseControlRange`, `buildWriteControlSettingsCommand(ranges)`, `buildControlRangeCommands`; control-range EEPROM footprint is larger (`getControlRangeEepromLength() == 8` vs 102's `4`) because it stores both inner and outer sensor ranges. `integratedControlRange() == false` (separate read from logs, unlike 102).
- measure interval / start delay are supported here (`getMeasureIntervalEeprom() = 0x20`, `getStartDelayEeprom() = 0x21`) — 102 shares the same slots but 212 is the protocol whose measurement/interval UI is actually enabled in `DevicePage.qml` (guarded by `modelDevice === "si3k"` there, so oddly 212 does NOT show the interval/delay fields in the current UI — likely a UI gap, see below).
- also has: `buildSaveSettingsCommand()`, `buildSetBaudRateCommand`/`buildResetBaudRateCommand`, control flags stubbed out (`getControlFlagsEeprom` etc. exist but are effectively unused placeholders per code comments "заглушка" = "stub").

## ProtocolSi3k (`src/services/serial/protocolsi3k.h/.cpp`)
- device type string: `"si3k"`.
- represents the SI-3K device family; the richest protocol — adds range-table and violation-counter support absent from 102/212 (default base-class no-ops).
- control config surface: standard `buildControlRangeReadCommand/parseControlRange/buildWriteControlSettingsCommand/buildControlRangeCommands`, plus a **distinct two-step date/time apply**: `getWriteDateTimeCommand() = 50`, then a separate `getApplyDateTimeCommand() = 51` that's appended in `buildSetDateTimeCommands` (`commands.append(buildCommand(getApplyDateTimeCommand(), 0, 0))`) — the only protocol that needs an explicit "commit" command after writing date/time.
- si3k-only config/setup surface (range table = per-time-slot temp/humidity presets, driven from `MainPage.qml`'s table UI, not `DevicePage.qml`):
  - `buildReadRangeTableTempsCommand()`, `buildReadRangeTableTimesCommand()`, `buildReadRangeTableTypeCommand()`
  - `parseRangeTable(tempData, timeData, typeByte) -> QVector<TableIntervals::RangeTableEntry>`
  - `buildWriteRangeTableCommand(const QVector<TableIntervals::RangeTableEntry>&)`
  - `buildReadViolationCountersCommand()`, `buildReadTotalTimeCommand()`, `parseViolationCounters(violationData, totalTimeData)`
- also supports timezone (`getTimezoneEepromLength() == 6`, unlike 102/212 which have 0).

## SerialProtocolDispatcher (`src/services/serial/serialprotocoldispatcher.h/.cpp`)
- responsibility: the QML-facing orchestration singleton (`QML_SINGLETON`, exposed as `fs_service.Services / SerialDispatcher`). Owns a registry of protocol factories keyed by type string (`"102"`, `"212"`, `"si3k"`, registered in `ApplicationContext::registerProtocols()`), decides which protocol is active, and marshals all calls into the manager's thread via `QMetaObject::invokeMethod(..., Qt::QueuedConnection)` (or `BlockingQueuedConnection` for `setActiveProtocol`, to avoid races before a subsequent op is queued).
- protocol selection: `registerProtocolFactory(type, factory)` populates `m_protocolFactories`/`m_protocolTypes` (drives `availableProtocols` QML property). `setActiveProtocol(type)` looks up the factory, builds a new `AbstractSerialProtocol`, and hands it to `m_manager->setProtocol()` (blocking call). This is exactly the hook a Setup Wizard would use to force a specific device type instead of probing.
- device discovery: `searchWithAllProtocols()` fills `m_pendingProtocols` from all registered types and starts `searchNextProtocol()`, which sets one protocol active then calls `connectWithRecovery()` (150ms-delayed `autoSearchComPorts()` on the manager). On failure (`onFailedToConnect`), it retries with the next protocol in the queue until exhausted, then emits `failedToConnect()`. `connectToDevice()` is a convenience wrapper: full search if no active protocol yet, else just retries the current one.
- **daemon handoff entry point**: `onDeviceFound(deviceType, port)` — if the manager isn't already connected, force-opens the given port via `manager->setPortOpen(port)` (skips search/handshake entirely) then immediately queues `readTempHumid()` and `readDateTimeFromDevice()`. Connected to `ApplicationContext::daemonFoundDevice` (see below) as well as `SerialManager::deviceFound`.
- si3k-specific pass-throughs: `preloadTableData()` (Q_INVOKABLE, calls `Si3kRangeTableHandler::readRangeTable()`), `writeDataToTable()` (calls `writeRangeTable(m_storage->getPreset())`), `readViolationCounters()`.
- other control: `closeActivePort()`, `downloadData()` (connects first if not connected, else queues `manager->updateAllData()`).
- signals: mostly a 1:1 proxy of `SerialManager`'s / `Si3kRangeTableHandler`'s signals (`deviceFound(type)` — note: dispatcher's version only carries `type`, not `port`; `connected()`/`disconnected()`; all the `*ReadFinished` signals; `rangeTableReadFinished`, `rangeTableWriteFinished`, `violationCountersReady`).
- QML exposure: `availableProtocols` (QStringList), `activeProtocol` (QString), `manager` (`SerialManager*`, `CONSTANT` — lets QML reach the manager directly, which is how `DevicePage.qml` calls `writeAllSettings()`).
- consumers: `MainPage.qml` (connect/download/table buttons — this is where the actual "Подключиться"/"Загрузить"/"Отключиться" state machine lives), `DevicePage.qml` (only touches `SerialDispatcher.manager.writeAllSettings()`), `ApplicationContext` (wires `daemonFoundDevice` into it).

## Si3kRangeTableHandler (`src/services/serial/si3ktablehandler.h/.cpp`)
- responsibility: si3k-only helper that downloads/uploads the 15-slot temperature/time range table and violation counters. Holds a raw `SerialManager*` and does a `dynamic_cast<ProtocolSi3k*>(m_manager->protocol())` internally (so it silently no-ops if a non-si3k protocol is active).
- `readRangeTable()`: reads 12 temp bytes + 12 time bytes + a type byte directly via `manager->requestData()` (not through the `AbstractSerialProtocol` command builders for the loop itself, though it does use `proto->buildReadEepromCommand`), then presumably parses via `proto->parseRangeTable(...)` and emits `rangeTableReadFinished(table)`.
- `writeRangeTable(table)` / `readViolationCounters()`: analogous write/read paths, emit `rangeTableWriteFinished()` / `violationCountersReadFinished(counters)`.
- QML exposure: `QML_SINGLETON` (`fs_service.Services / Si3kTableManager`), though QML mostly reaches it indirectly through `SerialDispatcher.preloadTableData()/writeDataToTable()/readViolationCounters()`.
- consumers: `SerialProtocolDispatcher` (wraps its calls in `QMetaObject::invokeMethod`), `ApplicationContext` (connects its signals into `UnifiedInfoStorage`/`TableModelIntervals`).

## DevicePage.qml (`src/ui/qml/DevicePage.qml`)
- purpose: the per-device **configuration form** — NOT the connect/scan UI (that's `MainPage.qml`). Two panels: a read-only left "Прочитанные параметры" (serial number, firmware, device time+timezone, si3k-only start delay/measure interval, inspection date) and a right "Настройки" (settings) form.
- backend bindings: `DeviceInfo` (=`UnifiedInfoStorage` singleton, `fs_service.Storage`) for essentially everything — `sn`, `fwVersion`, `dateTime`, `timezoneShift`, `startDelay`, `measureInterval`, `modelDevice` (drives per-device-type visibility: `si3k`/`102`/`212` checks scattered throughout), `getControlRangeLower/Upper(type)`, `setControlRange(type, min, max)`, `setDateTimeFromString`, `setInspectionDateFromString`, `setDateTimeNow`. Only one call into `SerialDispatcher`: `SerialDispatcher.manager.writeAllSettings()` on the "Записать настройки" (write settings) button.
- per-device-type UI gating observed: temperature combo-box preset only for non-212; external/internal sensor tab bar (`externalSensorBar`) only for `"212"`; humidity slider disabled for `"si3k"`; interval/delay fields only shown for `"si3k"` (note: 212 protocol *does* support interval/delay in the protocol layer, but the QML doesn't expose it — likely gap to check when building the wizard).
- user flow today: user edits fields/sliders locally (all writes go into `DeviceInfo` storage properties, purely in-memory, no immediate device I/O) → clicks "Записать настройки" → single `writeAllSettings()` call fires all writes (date/time, control range, measure interval, start delay, inspection date) sequentially with no feedback signal, no per-field success/failure, no progress indicator on this page.
- notably: this page has no connect/disconnect button, no port picker, no status indicator — it assumes a device is already connected (fields will just show stale/default data otherwise since nothing here triggers a read).

## DaemonPage.qml (`src/ui/qml/DaemonPage.qml`)
- purpose: NOT device-connection UI — it's a small settings panel for how the **separate daemon process** should behave when it silently launches this GUI app. Pure checkbox form bound to the `Settings` singleton (`fs_service.Storage`).
- three bindings, all read/write to `Settings`: `daemonGenReport` ("Отчет при запуске" — generate PDF report on daemon autostart), `daemonGenTable` ("Таблица при запуске" — generate table export on daemon autostart), `daemonLaunchGui` ("Запуск с интерфейсом" — open with GUI visible when daemon autostarts vs. headless).
- no serial/device backend calls at all. `Settings::daemonLaunchGui()` is read once in `ApplicationContext::parseOptions()` to decide `m_nogui`.

## Daemon handoff

The **daemon** is a separate executable (not in this file's scope) that watches for device connection independently and, on finding one, launches `fs_service` with two positional CLI args.

- `src/core/main.cpp`: `QCommandLineParser` defines positional args `device` and `port` (plus a `--report` flag not yet wired to anything, and a commented-out `--nogui` option). If both positional args are present, `options["daemonlaunch"] = true` and both values are packed into `QMap<QString,QString> args` (`args["device"]`, `args["port"]`).
- `ApplicationContext(nullptr, options)` is constructed with `daemonlaunch` in `options`; `ApplicationContext::parseOptions()` sets `m_nogui = daemonlaunch && !settings->daemonLaunchGui()` — i.e. the app goes headless *only if* the user hasn't explicitly enabled "launch with GUI" in Daemon settings (`DaemonPage.qml`'s `daemonLaunchGui` checkbox). If `m_nogui`, `initializeQmlTypes()`/QML engine loading are skipped entirely (`registerContextToQml` no-ops), and `initSerialManager()` immediately queues `updateAllData()` plus wires up PDF/table auto-export on `logsReadFinished` if the corresponding `Settings` flags are set.
- The actual device handoff: `main()` delays 50ms (so QML has finished loading before signals fire) then calls `appContext.parseArguments(args)`. `ApplicationContext::parseArguments()` checks both `device`/`port` are non-empty and emits `daemonFoundDevice(protocolName, port)`.
- `daemonFoundDevice` is connected (in `ApplicationContext::initConnections()`) to **two** dispatcher slots in sequence: `SerialProtocolDispatcher::setActiveProtocol(type)` then `SerialProtocolDispatcher::onDeviceFound(type, port)`. The latter is what actually force-opens the port (`SerialManager::setPortOpen`) and kicks off `readTempHumid()`/`readDateTimeFromDevice()` — this is the "go immediately to a connected state" behavior from the git log, entirely bypassing `autoSearchComPorts()`/handshake probing since the daemon already validated device type + port externally.
- `src/core/application/daemoncore.h/.cpp` (`DaemonCore` class): appears to be **dead/vestigial code** — it's a `QTimer`-based device-scan loop with `scanForDevices()`/`deviceConnected()`/`deviceDisconnected()` slots, but its core logic is commented out (`// factory->getManager("si3k")->auto_search_com_ports();` etc.) and it is never instantiated anywhere in `src/` (no `new DaemonCore` found by grep). The real daemon logic now lives entirely in the external daemon process + the CLI-arg handoff above; `DaemonCore` predates that design and can likely be deleted or should not be relied upon.

## Current device connect → configure flow (as it exists today)

1. **App start**: `ApplicationContext` builds `SerialManager` on its own thread, registers the three protocol factories (`102`/`212`/`si3k`) with `SerialProtocolDispatcher`, and calls `initComPort()` (opens no port yet, just configures a `QSerialPort` object: 9600-8N2).
2. **Connect (manual, GUI path)**: user clicks "Подключиться" in `MainPage.qml` → `SerialDispatcher.searchWithAllProtocols()` → dispatcher tries each registered protocol in turn: `setActiveProtocol(type)` (swaps `SerialManager`'s protocol, blocking-queued) then `autoSearchComPorts()` on the manager (opens each system serial port, sends a handshake command, checks `isValidHandshakeResponse`). First protocol+port combo that handshakes successfully → `SerialManager` emits `deviceFound(type, port)`.
3. **Connect (daemon handoff path)**: instead of step 2, `ApplicationContext::parseArguments` (from CLI args) emits `daemonFoundDevice(type, port)` → dispatcher's `setActiveProtocol` + `onDeviceFound` → `SerialManager::setPortOpen(port)` force-opens the already-known port and emits `deviceFound` directly, skipping the multi-protocol probing entirely.
4. **On deviceFound**: `SerialManager` starts its 8s poll timer (temp/humidity + date/time + device-state polling). `SerialProtocolDispatcher::onDeviceFound` additionally queues one-shot `readTempHumid()`/`readDateTimeFromDevice()` reads. `ApplicationContext`'s connection sets the active export table/pdf type. In the GUI, `MainPage.qml`'s connect button flips to "Загрузить" (ready to download) state.
5. **Download (GUI)**: user clicks "Загрузить" → `SerialDispatcher.downloadData()` (+`readViolationCounters()` for si3k) → queues `SerialManager::updateAllData()` on the manager thread, which sequentially reads device state, timezone, date/time, measure interval, start delay, control range/flags, serial number, firmware, inspection dates, temp/humid, and logs — populating `UnifiedInfoStorage` (`DeviceInfo` in QML) and emitting per-field `*ReadFinished` signals plus `readingStarted`/`readingFinished`.
6. **View/edit (GUI)**: `DevicePage.qml` displays the read values and lets the user edit settings fields (writes only touch in-memory `DeviceInfo` storage, no device I/O yet).
7. **Apply/write (GUI)**: user clicks "Записать настройки" → `SerialDispatcher.manager.writeAllSettings()` (direct cross-thread call, not routed through the dispatcher's queued-invoke wrapper pattern) → `SerialManager::writeAllSettings()` runs `writeDateTime()`, `writeControlRange()`, `writeMeasureInterval()`, `writeStartDelay()`, `writeInspectionDate()` sequentially, each building a protocol-specific command via `AbstractSerialProtocol` and sending with `sendCommands()` (fire-and-forget, no response verification). No signal marks completion of the write; no rollback/error surfacing exists.
8. **Disconnect**: "Отключиться" → `SerialDispatcher.closeActivePort()` → `SerialManager::closeSerialPort()` (resets baud rate, clears buffers, closes port, emits `disconnected()`), which also resets `UnifiedInfoStorage`'s device state/model to empty via `SerialProtocolDispatcher::onDisconnected()`.

### Gaps relevant to a Setup Wizard
- No discrete "apply configuration to device" method/signal beyond the blanket `writeAllSettings()` — no per-step success/failure, no confirmation read-back, no progress signal for the write path (unlike the read path, which has `readingStarted`/`readingFinished`/per-field signals).
- `writeAllSettings()` is invoked directly on `SerialManager` from QML rather than through `SerialProtocolDispatcher`'s queued-invoke pattern — a wizard should likely route through the dispatcher (or add a dispatcher-level wrapping method) for consistency and thread-safety.
- No generic connection-error signal (`handlePortError` is stubbed out/commented) — only `failedToConnect()` (search-level) and `disconnected()` exist.
- `SerialProtocolDispatcher::deviceFound(type)` (proxy signal) drops the `port` value that `SerialManager::deviceFound(type, port)` carries — a wizard wanting to display/confirm the port may need to read it another way (e.g. `SerialManager::portNumber()`, or listen to the manager's own signal instead of the dispatcher's).
- 212's measure-interval/start-delay protocol support is not exposed in `DevicePage.qml` at all (gated to si3k-only), despite `Protocol212` implementing the same EEPROM addresses/commands as si3k for those fields.
