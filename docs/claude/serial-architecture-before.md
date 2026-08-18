# Serial Layer — Pre-Refactor Map

Baseline for splitting `SerialManager` into transport/worker/protocol-discovery pieces.
Read `architecture.md` and `device-flow.md` first — this doc only adds depth/gaps and
flags concrete SRP/thread violations with file:line refs. Not a redesign proposal.

## 1. Thread model

- `ApplicationContext::initSerialManager()` (`applicationcontext.cpp:99-131`):
  `m_serialThread = new QThread(this)` (parented to `ApplicationContext`, i.e. main
  thread). `SerialManager` and `Si3kRangeTableHandler` are constructed with **no
  parent**, then `moveToThread(m_serialThread)` (`:104-108`) *before* the thread is
  started (`:114`). `SerialProtocolDispatcher` is constructed with `parent = this`
  (main thread) — it never moves, stays on the GUI/main thread for its whole life.
  `AbstractSerialProtocol` subclass instances are also parented to `m_serialManager`
  in the factory lambdas (`registerProtocols()`, `:137-151`), so they inherit
  `SerialManager`'s thread affinity (worker thread) automatically — safe, no separate
  moveToThread needed for protocol objects.
- **Worker thread**: `SerialManager`, `Si3kRangeTableHandler`, the active
  `AbstractSerialProtocol` instance, `QSerialPort` (created inside `initComPort()`,
  called via `Qt::QueuedConnection` at `applicationcontext.cpp:116`, so it's actually
  constructed on the worker thread despite being invoked from `initSerialManager()`
  on the main thread), `SerialManager`'s internal `QTimer *m_pollTimer`.
- **Main thread**: everything else — `ApplicationContext`, `SerialProtocolDispatcher`,
  `UnifiedInfoStorage`, QML engine/UI, `ExportManager`.
- Blocking I/O (`waitForReadyRead`, `waitForBytesWritten`, `QThread::msleep`) inside
  `SerialManager::requestData`/`sendCommands`/`resetSpeed`/`setHighBaudRate`
  (`serialmanager.cpp:218-293, 789-852`) all execute on the worker thread's own event
  loop, blocking *only* that thread — confirmed fine, not a UI-freeze risk. This is the
  one blocking-call pattern that's explicitly OK per the task brief.

### Cross-thread calls that bypass the dispatcher's queued-invoke wrapper

The normal pattern (used everywhere in `SerialProtocolDispatcher`) is
`QMetaObject::invokeMethod(m_manager, [...]{ ... }, Qt::QueuedConnection)` (or
`BlockingQueuedConnection` for `setActiveProtocol`, intentionally, to serialize protocol
swap before the next queued op). Exhaustive search for calls that skip this:

1. **`src/ui/qml/DevicePage.qml:394`** — `SerialDispatcher.manager.writeAllSettings();`
   called directly from QML (main/GUI thread) on the `SerialManager*` exposed via
   `SerialProtocolDispatcher::manager()` (`Q_PROPERTY ... CONSTANT`,
   `serialprotocoldispatcher.h:32`). This is a **direct synchronous cross-thread method
   call** — `writeAllSettings()` is a plain public slot, not itself thread-marshaled
   (unlike `initComPort()` which self-guards with `thread() != QThread::currentThread()`
   at `serialmanager.cpp:95-99`). `writeAllSettings()` has no such guard, so this call
   executes serial I/O (`sendCommands` → `write`/`waitForBytesWritten`) **on the QML/main
   thread**, not the worker thread — a real bug, already flagged in `device-flow.md`,
   confirmed here as the only such instance in QML (grep across all of `src/ui/qml/` for
   `.manager.` / `Si3kTableManager.` found nothing else).
2. **`applicationcontext.cpp:62-64`** (dtor) — `closeSerialPort()` is called via
   `QMetaObject::invokeMethod(..., Qt::BlockingQueuedConnection)`, i.e. correctly
   marshaled (blocking is intentional/safe here since it's shutdown, main thread waits).
   Not a violation, listed for completeness.
3. **`Si3kTableManager` QML singleton** (`applicationcontext.cpp:262`,
   `qmlRegisterSingletonInstance(..., "Si3kTableManager", m_si3kTableHandler)`) —
   registers a worker-thread-affine object directly as a QML singleton. This is
   fragile-by-construction (nothing stops a future QML change from calling one of its
   plain public methods — `readRangeTable()`/`writeRangeTable()`/
   `readViolationCounters()`, `si3ktablehandler.h:21-23` — directly, since they are not
   currently `Q_INVOKABLE`/slots, QML *cannot* call them today, so no live bug, but the
   registration itself invites one). Actual QML consumption goes through
   `SerialDispatcher.preloadTableData()/writeDataToTable()/readViolationCounters()`
   instead, which do wrap correctly (`serialprotocoldispatcher.cpp:116-135`) — except
   note `readViolationCounters()` (`:130-135`) invokes on `m_si3kTableHandler` directly
   rather than `m_manager`, unlike the other two which invoke on `m_manager` and call
   `m_si3kTableHandler->...()` from inside that lambda. Functionally equivalent (both
   objects share the worker thread) but inconsistent invocation target — worth
   normalizing during the split.
- No other direct `SerialManager`/`Si3kRangeTableHandler` method calls found from the
  main thread outside `SerialProtocolDispatcher` and the two `ApplicationContext` spots
  above (`initComPort` queued call, dtor's blocking-queued `closeSerialPort`).

## 2. Ownership

- **Construction** — all in `ApplicationContext::initSerialManager()`
  (`applicationcontext.cpp:99-131`):
  - `SerialManager` — `new SerialManager(m_unifiedStorage)`, no `QObject` parent
    (moved to thread instead).
  - `Si3kRangeTableHandler` — `new Si3kRangeTableHandler(m_serialManager)` — takes a
    raw `SerialManager*` in its ctor but that's a plain member reference, **not** a
    `QObject` parent (its ctor does `QObject(parent)` with `parent` defaulted to
    `nullptr` — `si3ktablehandler.cpp:4-8`); also separately `moveToThread`'d.
  - `SerialProtocolDispatcher` — `new SerialProtocolDispatcher(m_serialManager,
    m_si3kTableHandler, m_unifiedStorage, this)` — parented to `ApplicationContext`
    (main thread), holds raw non-owning pointers to the other two.
  - Protocol objects (`Protocol102`/`Protocol212`/`ProtocolSi3k`) — **factory pattern**:
    `SerialProtocolDispatcher::registerProtocolFactory(type, factory)` populates
    `m_protocolFactories`/`m_protocolTypes`; factories registered in
    `ApplicationContext::registerProtocols()` (`:133-152`), each a lambda
    `std::make_unique<ProtocolXXX>()` with `p->setParent(m_serialManager)` — so the
    *previous* protocol object, if any, is not explicitly deleted by the factory; it's
    owned via `std::unique_ptr<AbstractSerialProtocol> m_protocol` inside `SerialManager`
    (`serialmanager.h:109`), and `SerialManager::setProtocol()` (`serialmanager.cpp:60-66`)
    does `m_protocol = std::move(protocol)`, which destroys the old one via the
    `unique_ptr` assignment — the redundant `setParent(m_serialManager)` in the factory
    lambda is dead weight (never relied on for destruction, `unique_ptr` already owns it;
    only matters if something reached it via `findChild` — nothing does).
- **Destruction** — `ApplicationContext::~ApplicationContext()` (`:58-73`): stops the
  thread first (`BlockingQueuedConnection`-invoked `closeSerialPort()`, then
  `m_serialThread->quit(); m_serialThread->wait();`), *then* manually `delete
  m_serialManager; delete m_si3kTableHandler;` (no parent → must be deleted explicitly),
  then `delete m_serialThread`. `SerialProtocolDispatcher` is parented to
  `ApplicationContext` so it's cleaned up automatically by `QObject` parent-child
  teardown (implicit, not in this dtor body) — but note it's deleted *after* this dtor
  body returns (base `QObject` destructor runs after the derived body), i.e. after
  `SerialManager` is already gone; harmless since the dispatcher doesn't touch the
  manager in its own dtor (`= default`).

## 3. `SerialManager` responsibility inventory (the "god class" surface)

Every public method / slot, one line each, tagged by responsibility category.

| Method | Category |
|---|---|
| `SerialManager(storage, parent)` / `~SerialManager()` | lifecycle |
| `setProtocol(unique_ptr<AbstractSerialProtocol>)` | protocol mgmt |
| `protocol()` / `type()` | protocol mgmt |
| `portNumber()` | port lifecycle (parses digits out of port name string) |
| `clear()` / `flush()` | raw I/O |
| `setPortOpen(port)` | port lifecycle (daemon-handoff force-open, no probe) |
| `initComPort()` | port lifecycle (QSerialPort construction/config) |
| `autoSearchComPorts()` | port lifecycle + device identification (combined!) |
| `manualPortConnect()` | port lifecycle + device identification + triggers full read |
| `closeSerialPort()` | port lifecycle |
| `isConnected()` | port lifecycle |
| `requestData(cmd, timeouts)` | raw I/O (blocking write+read+response accumulation) |
| `splitCommands(bytes)` | raw I/O (command-frame chunking helper) |
| `sendCommands(bytes)` | raw I/O (fire-and-forget write, no response read) |
| `tryRecoverFromSpeedConflict()` | baud-rate negotiation / recovery (dead-ish, only called from a commented-out call site) |
| `updateAllData()` (slot) | orchestration — sequences ~11 other read slots |
| `readDateTimeFromDevice()` (slot) | per-field read + storage write |
| `readFirmwareVersion()` (slot) | per-field read + storage write |
| `readSerialNumber()` (slot) | per-field read + storage write |
| `readLogs()` (slot) | log reading + baud-rate negotiation + storage write (does 3 jobs at once, see below) |
| `readControlRange()` (slot) | per-field read (branches to flags vs ranges) |
| `readControlFlags()` (slot) | per-field read + storage write |
| `readControlRanges()` (slot) | per-field read + storage write |
| `readTimezone()` (slot) | per-field read + storage write |
| `readMeasureInterval()` (slot) | per-field read + storage write |
| `readStartDelay()` (slot) | per-field read + storage write |
| `readInspectionDate()` (slot) | per-field read + storage write |
| `readDeviceState()` (slot) | per-field read + storage write |
| `readTempHumid()` (slot) | per-field read + storage write |
| `writeDateTime()` (slot) | per-field write |
| `writeControlRange()` (slot) | per-field write (reads current values back out of `UnifiedInfoStorage` — storage read, not just write) |
| `writeMeasureInterval()` (slot) | per-field write |
| `writeStartDelay()` (slot) | per-field write |
| `writeInspectionDate()` (slot) | per-field write |
| `writeAllSettings()` (slot) | orchestration — sequences 5 write slots, no error propagation |

Private helpers also worth flagging for the split: `pollPorts()` (polling/orchestration),
`identifyDevice()` (device identification, calls both handshake **and** state read),
`setHighBaudRate()`/`resetSpeed()` (baud-rate negotiation, each does raw I/O + protocol
parsing + storage-adjacent state), `dumpLogsRaw()` (dead debug helper, called from a
commented-out line only), `delay()` (raw I/O helper, unused — no call site found in
`serialmanager.cpp`).

**Concrete SRP violations to note for the split:**
- `readLogs()` (`serialmanager.cpp:701-774`) alone does: log-block I/O, baud-rate
  up/down negotiation (`setHighBaudRate`/`resetSpeed`), timestamp EEPROM reads,
  control-range parsing (`integratedControlRange()` branch), log parsing, inspection-gap
  detection heuristic, transfer-speed telemetry logging, and storage writes
  (`m_storage->setLogData`) — a single method spanning transport, protocol, business
  logic (gap detection), and storage responsibilities.
- Every `read*`/`write*` slot directly calls `m_storage->set*`/`get*` — `SerialManager`
  is hard-wired to `UnifiedInfoStorage` (constructor-injected, `serialmanager.h:21`),
  meaning "read a field from the device" and "persist it to the app's data store" are
  not separable today without touching every slot body.
- `identifyDevice()` (private, `serialmanager.cpp:173-193`) both performs the handshake
  *and* reads+stores device state — device identification and device-state polling are
  entangled from the very first successful connection.

## 4. `AbstractSerialProtocol` contract

`abstractserialprotocol.h` — **almost entirely pure virtual** (confirmed): every method
is `= 0` except two protected non-virtual helpers (`calculateChecksum`,
`selectBits`, `:165-179`) and exactly two responsibility groups that get base-class
default (non-pure) implementations returning empty/0/false:
- **Range table** (`getRangeTableTempStart/TimeStart/TypeAddr/Count`,
  `buildReadRangeTableTemps/Times/TypeCommand`, `parseRangeTable`,
  `buildWriteRangeTableCommand`, `:145-154`)
- **Violation counters** (`getViolationCountersEepromStart`, `getTotalTimeReadCommand`,
  `buildReadViolationCountersCommand`, `buildReadTotalTimeCommand`,
  `parseViolationCounters`, `:157-162`)

Every other group (handshake, date/time, device state, EEPROM, logs, settings
persistence, inspections, firmware/serial number, timezone, control range, control
flags, measure interval/start delay, temp/humid, baud rate) is **pure virtual** — 102
and 212 must stub-implement range table + violation counters (never overridden, base
defaults apply — confirmed by grep, no `getRangeTableTempStart`/etc. overrides in
`protocol102.h`/`protocol212.h`) but must write real, non-trivial bodies for everything
else even where the concept barely applies to that device family (e.g. 212's control
flags: `getControlFlagsEeprom() const { return 0; }`,
`parseControlFlags(...) { return 0; }`, `protocol212.cpp:365-378`, source comment marks
this block "заглушка" = stub).

Implementation matrix (verified against source, not just device-flow.md's prior pass):

| Group | Protocol102 | Protocol212 | ProtocolSi3k |
|---|---|---|---|
| Handshake/identify | real | real | real |
| Date/time | real, no separate apply (`getApplyDateTimeCommand()==0x00`) | real, no separate apply | real, **two-step**: `getWriteDateTimeCommand()=50` then explicit `getApplyDateTimeCommand()=51` appended in `buildSetDateTimeCommands` |
| Device state | real | real | real |
| EEPROM raw | real (generic) | real (generic) | real (generic) |
| Logs | real; `integratedControlRange()==true` (range embedded in log block) | real; `integratedControlRange()==false` | real; `integratedControlRange()==false` |
| Control range | real (`getControlRangeEepromLength()==4`) | real (`==8`, dual sensor) | real |
| Control flags | real (`0x18`, length 1) | **stub** (0/0, `supportsControlFlags()==false`) | **stub** (`supportsControlFlags()==false`, `protocolsi3k.cpp:522-525`) |
| Measure interval/start delay | supported (shared EEPROM-based impl w/ 212) | supported (`0x20`/`0x21`) | supported |
| Baud rate negotiation | real (set 115200 + reset to 9600, distinct parse for each) | real (same shape) | **stub** — no baud switching support (per device-flow.md, unaffected by the recent parse-fix since it never engages) |
| Range table | base default (empty/0) — no override | base default — no override | real: `0x24`/`0x32`/`0x3F`/count 15 (`protocolsi3k.h:135-138`) |
| Violation counters | base default | base default | real: EEPROM start `24`, total-time cmd `54` (`protocolsi3k.h:149-150`) |
| Timezone | `getTimezoneEepromLength()==0` (unsupported) | `==0` (unsupported) | `==6` (supported) |
| Firmware/serial number | real | real | real |
| Inspections | real | real | real |

Net: **no protocol has to stub range table/violation counters manually** (base class
covers that for free) — the only groups genuinely stubbed *in the derived class itself*
(not covered by a base default) are control flags for 212/si3k and baud rate for si3k,
plus timezone-length-0 as a soft "unsupported" signal rather than a true stub. This is a
smaller stub surface than the pure-virtual count alone would suggest, but it does mean
the interface is broader than any single device family's real capability set — a
capability-query/optional-interface design (already partially present via
`supportsControlFlags()/supportsControlRanges()`) is the only thing currently keeping
`SerialManager` from `dynamic_cast`-branching per protocol type (it still does exactly
that one `dynamic_cast<ProtocolSi3k*>` in `Si3kRangeTableHandler`, see §8).

## 5. `SerialProtocolDispatcher` — thin coordinator or not?

`serialprotocoldispatcher.cpp` is **251 lines**, `.h` is **151 lines**. Verdict: **mostly
thin**, but not purely a proxy — it holds two pieces of real state/logic beyond
signal-forwarding:

1. **Discovery state machine** — `m_pendingProtocols` (QStringList), `m_isSearching`
   (bool guard), `searchNextProtocol()` (`:68-80`), `connectWithRecovery()` (`:82-98`,
   a 150ms `QTimer::singleShot` + queued `autoSearchComPorts()` call), and
   `onFailedToConnect()` (`:178-187`, decides whether to advance the search or give up
   based on `m_isSearching`) together implement genuine sequential-retry business logic
   — this is not proxying, it's real control flow that would need to live somewhere in
   any split (candidate: a dedicated `ProtocolDiscovery`/`DeviceScanner` class).
2. **Protocol factory registry** — `m_protocolFactories`
   (`QMap<QString, std::function<...>>`), `m_protocolTypes`, `registerProtocolFactory()`,
   `createProtocol()` (`:18-36`) — a real registry pattern, not just a pass-through.
3. Everything else genuinely is thin proxying: ~15 `connect(m_manager, &Signal, this,
   &Signal, Qt::QueuedConnection)` one-liners in `connectManagerSignals()`
   (`:189-252`, over 60 of the 251 lines are this block alone), and slot bodies that are
   1-3 line `QMetaObject::invokeMethod` wrappers (`closeActivePort`, `preloadTableData`,
   `writeDataToTable`, `readViolationCounters`, `downloadData`).
- `onDeviceFound()` (`:148-168`) does slightly more than proxy: it sets `m_activePort`,
  emits `activePortChanged`, conditionally force-opens the port, and unconditionally
  queues two follow-up reads (`readTempHumid`, `readDateTimeFromDevice`) — this is
  daemon-handoff-specific orchestration logic living in the dispatcher.
- `onDisconnected()`/`onFailedToConnect()` (`:171-187`) also reach directly into
  `UnifiedInfoStorage` (`m_storage->setDeviceState(...)`, `setModelDevice(" ")`) —
  **the dispatcher has a direct storage dependency and writes to it**, which is a
  second cross-cutting concern (state-reset-on-disconnect) beyond pure signal routing.

Conclusion for the redesign decision: this class is **not** safely deletable outright —
it owns the discovery/retry state machine and the factory registry, both of which are
real responsibilities that need a home. But ~70% of its current line count genuinely is
mechanical proxying/wrapping that could shrink drastically if `SerialManager` itself
exposed a thread-safe async API (removing the need for callers to wrap every call in
`QMetaObject::invokeMethod`).

## 6. Discovery / identification flow (exact sequence)

**Manual/GUI search path** (`searchWithAllProtocols()`):
1. Guard: if `m_isSearching`, no-op (`serialprotocoldispatcher.cpp:57-58`).
2. `m_pendingProtocols = m_protocolTypes` (all registered types, in registration order:
   `"102"`, `"si3k"`, `"212"` per `applicationcontext.cpp:137-151`), `m_isSearching = true`.
3. `searchNextProtocol()`: pops one type off `m_pendingProtocols`, calls
   `setActiveProtocol(type)` (creates a fresh protocol instance via factory, hands it to
   `SerialManager::setProtocol()` over `BlockingQueuedConnection`), then
   `connectWithRecovery()`.
4. `connectWithRecovery()`: after a 150ms `QTimer::singleShot` delay, queues
   `SerialManager::autoSearchComPorts()` via `Qt::QueuedConnection`.
5. `SerialManager::autoSearchComPorts()` (worker thread, `serialmanager.cpp:130-151`):
   iterates **every** `QSerialPortInfo::availablePorts()`, for each: sets port name,
   opens R/W, if open calls `identifyDevice()` (sends handshake command + reads device
   state, `:173-193`); first port where `isValidHandshakeResponse()` is true → emits
   `deviceFound(type, port)` and returns `true`; otherwise closes that port and tries
   the next. Exhausts all ports without success → emits `failedToConnect()`.
6. On `SerialManager::deviceFound` → `SerialProtocolDispatcher::onDeviceFound()` (queued
   connection, `connectManagerSignals()` `:191-193`) — sets `m_isSearching = false`,
   port state, and (since `m_manager->isConnected()` is already true from step 5) skips
   the `setPortOpen` re-open, but still queues `readTempHumid()`/`readDateTimeFromDevice()`
   and emits its own `deviceFound(type)` (port-less).
7. On `SerialManager::failedToConnect` → `SerialProtocolDispatcher::onFailedToConnect()`
   (queued) — if still searching, calls `searchNextProtocol()` again (retry with next
   protocol type in the queue); once `m_pendingProtocols` is empty,
   `searchNextProtocol()` itself sets `m_isSearching = false` and emits the dispatcher's
   own `failedToConnect()` (`:70-74`), and `onFailedToConnect()`'s else-branch (reached
   only when *not* searching, e.g. a later standalone `autoSearchComPorts` failure)
   additionally resets storage device state/model.

**Daemon-handoff path** (device+port already known, skips all of the above):
1. `main.cpp` positional args `device`/`port` → `ApplicationContext::parseArguments()`
   emits `daemonFoundDevice(protocolName, port)` (after the 50ms QML-ready delay).
2. `initConnections()` wires this to **two** dispatcher slots in sequence
   (`applicationcontext.cpp:222-225`): `setActiveProtocol(type)` then
   `onDeviceFound(type, port)`.
3. `setActiveProtocol` swaps in the matching protocol (blocking-queued, same as step 3
   above, no scanning).
4. `onDeviceFound(type, port)` — since `m_manager->isConnected()` is false at this point,
   it queues `SerialManager::setPortOpen(port)` (`serialmanager.cpp:118-128`), which
   force-opens the named port with **no handshake/probe at all** and unconditionally
   emits `deviceFound(type, port)` — the daemon is trusted to have already validated the
   device. Then, same as the manual path, queues `readTempHumid`/`readDateTimeFromDevice`.
- Net difference: manual path probes N ports × identifyDevice() per candidate protocol;
  daemon path does zero I/O validation before declaring success — a wrong/stale
  device/port pair from the daemon would silently "succeed" here and only surface as
  garbage data on the first read.

## 7. Error handling model

- Signals: `SerialManager::failedToConnect()` (search exhausted — see §6),
  `SerialManager::disconnected()` (manual close only — see below), no third
  state/signal exists for "connection lost mid-session" (see gap below).
- `SerialManager::handlePortError(QSerialPort::SerialPortError)`
  (`serialmanager.cpp:299-341`) is connected to `QSerialPort::errorOccurred` at
  `initComPort()` time (`:113`) but its **entire body is commented out** — confirmed a
  dead stub, matches device-flow.md. Every `QSerialPort` error (device unplugged mid-
  session, permission error, resource error, etc.) is silently swallowed — no signal,
  no log line, nothing. This is the single biggest error-handling gap: a physical
  disconnect during an active session produces no user-visible feedback at all (this
  may well explain the "not fully explained" tail-of-log device-loss symptom noted in
  `device-flow.md`'s baud-rate bug writeup — worth re-investigating once
  `handlePortError` is wired up).
- No retry/backoff logic anywhere in `SerialManager` itself. The only retry logic in the
  whole layer is `SerialProtocolDispatcher`'s protocol-type cycling in `searchNextProtocol()`
  (§5/§6) — that retries by *changing protocol*, not by re-trying the same
  protocol/port combination after a transient failure. `connectToDevice()`
  (`serialprotocoldispatcher.cpp:100-106`) retries the *current* protocol once via
  `connectWithRecovery()` if `m_activeProtocol` is already set, but that's a single
  attempt, not a backoff loop.
- `tryRecoverFromSpeedConflict()` (`serialmanager.cpp:195-216`) is a baud-mismatch
  recovery routine (force 115200, retry handshake ×3, reset to 9600, retry ×3) but its
  **only call site is commented out** (`serialmanager.cpp:181`,
  `serialprotocoldispatcher.cpp:88-93`) — currently dead code, not exercised.
- Write path (`writeAllSettings()` and friends) has **zero** error signaling — no
  per-field success/failure, no read-back verification, no `settingsWriteFinished`
  failure variant (the signal always fires unconditionally at the end of
  `writeAllSettings()`, `serialmanager.cpp:402-410`, regardless of whether any of the
  five underlying writes actually succeeded on the wire).

## 8. `Si3kRangeTableHandler` coupling to `SerialManager`

Confirmed **tightly coupled**, not a separate concern in any meaningful sense today:

- Holds a raw `SerialManager *m_manager` (`si3ktablehandler.h:31`), no interface/
  abstraction — depends on the concrete class directly.
- `readRangeTable()`/`writeRangeTable()`/`readViolationCounters()`
  (`si3ktablehandler.cpp:10-103`) each start with
  `dynamic_cast<ProtocolSi3k*>(m_manager->protocol())` — reaches through
  `SerialManager` into its currently-active protocol and downcasts, silently no-oping
  (with just a log line) if a non-si3k protocol is active. This is the one place in the
  whole codebase that breaks the `AbstractSerialProtocol` abstraction via `dynamic_cast`
  (noted in device-flow.md; confirmed the only occurrence via grep of the file).
- Calls `m_manager->requestData(cmd, timeout, timeout)` **directly** for its own I/O
  (`:18, 31, 42, 91-92`) — bypassing every one of `SerialManager`'s own `read*` slots
  entirely; it re-implements a bespoke read loop (byte-at-a-time EEPROM reads for temp/
  time table entries) using `SerialManager` purely as a transport (`requestData`) +
  protocol accessor (`m_manager->protocol()`), not as a "read this field" facade.
- Calls `m_manager->sendCommands(commands)` directly for writes (`:74`) — same pattern,
  bypasses `SerialManager`'s write slots.
- **Duplicates protocol constants instead of using the protocol's own accessors**: the
  EEPROM addresses `0x24`/`0x32`/`0x3F` and count `12`/`12` are hardcoded literals in
  `si3ktablehandler.cpp:17, 30, 41, 16, 29` even though `ProtocolSi3k` already exposes
  the *same* values via `getRangeTableTempStart()==0x24`, `getRangeTableTimeStart()==0x32`,
  `getRangeTableTypeAddr()==0x3F`, `getRangeTableCount()==15` (`protocolsi3k.h:135-138`)
  — the AbstractSerialProtocol interface designed exactly for this (§4) is defined but
  never called from `Si3kRangeTableHandler`; `12` vs. `getRangeTableCount()==15` is also
  a latent inconsistency (temp/time loops hardcode 12 iterations, not the protocol's
  own count of 15 — unclear if intentional, worth flagging to the redesign).
- Net assessment: `Si3kRangeTableHandler` is really "a second, si3k-specific,
  hand-rolled I/O orchestrator that happens to borrow `SerialManager`'s transport
  primitives (`requestData`/`sendCommands`) and protocol pointer" rather than a client
  of a clean `SerialManager` API. Splitting `SerialManager` into transport/worker
  layers should fold this class's I/O patterns into whatever replaces
  `requestData`/`sendCommands`, and have it depend on `AbstractSerialProtocol`'s
  declared si3k-only accessors instead of re-deriving the same addresses.

## Summary of what most needs splitting

1. `SerialManager::requestData`/`sendCommands`/`splitCommands` + `QSerialPort` lifecycle
   → **transport** (thread-confined I/O primitive, no protocol/storage knowledge).
2. `read*`/`write*`/`updateAllData`/`writeAllSettings` slots → **worker/orchestrator**
   (sequences transport + protocol calls, currently also does storage writes inline —
   should emit data instead of reaching into `UnifiedInfoStorage` directly).
3. `autoSearchComPorts`/`identifyDevice`/`setPortOpen` + dispatcher's
   `m_pendingProtocols`/`searchNextProtocol`/`connectWithRecovery` → **discovery**
   (currently split awkwardly across both classes — `SerialManager` does the per-port
   probe, `SerialProtocolDispatcher` does the per-protocol-type retry loop).
4. `setHighBaudRate`/`resetSpeed`/`tryRecoverFromSpeedConflict` → **baud-rate
   negotiation** (currently embedded in `SerialManager`, entangled with `readLogs()`).
5. `Si3kRangeTableHandler` → should become a client of whatever the worker/transport
   split produces, not a second bespoke I/O path with duplicated protocol constants.
6. `handlePortError` needs a real implementation wired to a real error signal before
   any of the above split matters much operationally — right now mid-session hardware
   errors are invisible regardless of how the classes are divided.
