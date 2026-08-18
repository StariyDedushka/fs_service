# Serial/protocol/storage — target architecture

Design for the phases in `refactoring-plan.md`. Every class below either already exists
(kept, possibly slimmed) or is new architecture-only glue — **no command byte, EEPROM
address, checksum, or parsing routine changes anywhere in this document**; see
`data-integrity.md` for the exact list of what stays untouched.

## Why not delete `SerialProtocolDispatcher`

Per `serial-architecture-before.md` §5: it holds two genuine responsibilities (the
cross-protocol discovery/retry state machine, and the protocol factory registry) that
aren't just proxying. Deleting it would mean either duplicating that logic elsewhere or
pushing it onto the worker (recreating a god object there instead). **Kept**, shrunk to
exactly those two responsibilities plus being the one stable, main-thread, QML-facing
"current connection" singleton — analogous to how `ExportManager` stays a thin
registry+facade in the reports layer.

## Target class map

```
Main thread                                    Worker thread (m_serialThread, unchanged)
────────────                                    ─────────────────────────────────────────
QML ──bindings──► DeviceStatus (NEW)
QML ──bindings──► LogRepository (NEW)
QML ──edits────► ReportMetadata (NEW)
QML ──bindings──► SerialProtocolDispatcher (KEPT, slimmed)
                        │
                        │ Qt::QueuedConnection (both directions, unchanged pattern)
                        ▼
                  SerialDeviceWorker (RENAMED from SerialManager, storage dependency
                        │               removed — emits typed signals instead)
                        │
              ┌─────────┴─────────┐
              ▼                   ▼
      SerialTransport (NEW)   AbstractSerialProtocol (KEPT, byte logic untouched)
      owns QSerialPort            ├─ Protocol102 (KEPT)
      raw I/O only                ├─ Protocol212 (KEPT)
                                   └─ ProtocolSi3k (KEPT)

      DeviceDiscovery (NEW, worker thread) — extracted port-scan+handshake loop,
        used by SerialProtocolDispatcher's retry state machine via queued calls

      Si3kRangeTableHandler (KEPT, cleaned up — uses AbstractSerialProtocol's own
        si3k accessors instead of duplicated constants; still worker thread)

ExportManager/StorageExportAdapter (KEPT) ──now reads from──► DeviceStatus + LogRepository
                                                                + ReportMetadata (3 small
                                                                sources instead of 1 god
                                                                object; IExportDataProvider
                                                                interface itself unchanged)

DataBridge (KEPT, push-based already) ──re-pointed to──► DeviceStatus/LogRepository signals
                                                            instead of UnifiedInfoStorage's
```

## New/changed classes

### `SerialTransport` (new)
Responsibility: **only** raw serial I/O. No protocol knowledge, no storage knowledge.
- `bool open(const QString &portName)` / `close()` / `isOpen()`
- `QByteArray requestData(const QByteArray &cmd, int interPacketTimeoutMs, int
  globalTimeoutMs)` — moved verbatim from `SerialManager::requestData` (body unchanged,
  same blocking-within-worker-thread pattern, confirmed safe per
  `serial-architecture-before.md` §1).
- `void sendCommands(const QByteArray &cmd)` — moved verbatim from `SerialManager
  ::sendCommands`.
- `void setBaudRate(qint32)` — thin wrapper.
- Signals: `opened()`, `closed()`, `errorOccurred(QSerialPort::SerialPortError)` — the
  last one is what finally gives `handlePortError` (confirmed dead stub) a live signal
  to wire up; the *handling* of it (log + surface to UI) belongs to whatever composes
  `SerialTransport`, not to transport itself.
- Lives on the worker thread (same thread `SerialManager` lives on today — no new
  threading introduced, just a narrower class boundary within the same thread).

### `SerialDeviceWorker` (renamed/slimmed from `SerialManager`)
Same responsibility as today's per-field read/write orchestration, **minus all
`UnifiedInfoStorage` calls**. Every `read*`/`write*` slot keeps its exact command-
building/parsing call into `AbstractSerialProtocol` unchanged, but instead of `m_storage
->setSn(value)` it does `emit serialNumberRead(value)`.
- Owns `SerialTransport` and the active `std::unique_ptr<AbstractSerialProtocol>`
  (unchanged ownership shape).
- `readLogs()` keeps its exact parsing/baud-negotiation/inspection-gap-detection body
  (data logic untouched) but the trailing `m_storage->setLogData(logs)` becomes `emit
  logsRead(logs)`.
- **Signal payload audit** (the one real API change, not a data change): several
  existing signals are bare notifications today that only work because callers re-read
  a shared `UnifiedInfoStorage` afterward — `dateTimeReadFinished()`,
  `timezoneReadFinished()`, `intervalReadFinished()`, `startDelayReadFinished()`,
  `inspectionDatesReadFinished()`, `allControlRangesReadFinished()`. Without a shared
  storage to pull from, these **must carry their value directly**:
  `dateTimeReadFinished(QDateTime)`, `timezoneReadFinished(int shift)`,
  `intervalReadFinished(int minutes)`, `startDelayReadFinished(int minutes)`,
  `inspectionDatesReadFinished(QVector<Data::Inspection>)`,
  `allControlRangesReadFinished()` stays bare (it's a "batch done" marker; the
  individual `controlRangeReadFinished(type,lower,upper)` signal per sensor, which
  already carries data, is what actually delivers values). Already-payload-carrying
  signals (`firmwareVersionReadFinished(QString)`, `serialNumberReadFinished(QString)`,
  `controlRangeReadFinished(type,lower,upper)`, `logDataReady`/`logsRead`) are unchanged
  in shape. This is purely a delivery-mechanism change — the value computed and its
  meaning are identical to today.
- `writeControlRange()` currently reads pending-edit values back out of
  `UnifiedInfoStorage` before building the write command — becomes a parameterized slot
  taking the values as arguments (`writeControlRange(QMap<Sensors::ReadingType,
  std::pair<int,int>> ranges)`) supplied by the caller (ultimately `DevicePage.qml`'s
  own local edit state, see below) instead of pulled from a shared store.
- No longer constructor-injected with `UnifiedInfoStorage*` — constructed with just a
  `SerialTransport*` (or owns one internally).

### `DeviceDiscovery` (new, worker thread)
Extracted from `SerialManager::autoSearchComPorts()`/`identifyDevice()`. Responsibility:
given one already-active protocol, try every available port and report success/failure.
Does **not** own the cross-protocol retry loop (that stays in the dispatcher, matching
today's split of "per-port probing" vs. "per-protocol-type retry").
- `void probeAllPorts()` — iterates `QSerialPortInfo::availablePorts()`, same
  open+handshake+state-read sequence as today's `identifyDevice()` (byte-level logic
  unchanged), emits `deviceFound(QString type, QString port)` or `probeFailed()`.
- Depends on `SerialTransport` + the currently-active `AbstractSerialProtocol` (same
  dependencies `SerialManager` already has today, just isolated into their own class).

### `SerialProtocolDispatcher` (kept, responsibility unchanged in kind, narrower in scope)
Keeps: protocol factory registry (`registerProtocolFactory`/`createProtocol`), the
cross-protocol retry state machine (`m_pendingProtocols`/`searchNextProtocol`), the
daemon-handoff entry point (`onDeviceFound` force-open path), `activeProtocol`/
`activePort` properties, and its role as the QML-facing stable singleton.
**Removes**: the direct `UnifiedInfoStorage` writes in `onDisconnected()`/
`onFailedToConnect()` — a connection-state reset belongs to whoever now owns
"is a device connected" (a small piece of `DeviceStatus`, populated via a
`connectionLost()`/`deviceFound()` signal from the dispatcher itself — main thread to
main thread, ordinary connection, no threading concern).
Talks to `SerialDeviceWorker` and `DeviceDiscovery` exactly the way it talks to
`SerialManager` today — same `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`
wrapping pattern, unchanged.

### `AbstractSerialProtocol` / `Protocol102` / `Protocol212` / `ProtocolSi3k` (kept)
Byte-level command/parsing logic **completely untouched** — see `data-integrity.md`.
One allowed cleanup: `buildCommand()`/`calculateChecksum()` are byte-identical across
all three (verified) and can be hoisted into the shared base class as a single
non-virtual implementation, eliminating 3× duplication with **zero output change**. Do
this only as an isolated, easily-revertable commit with a before/after byte comparison,
per `data-integrity.md`'s verification method — not bundled with any other change.

### `Si3kRangeTableHandler` (kept, cleaned)
Stops hardcoding `0x24`/`0x32`/`0x3F`/`12` and instead calls the already-existing
`ProtocolSi3k`/`AbstractSerialProtocol` accessors (`getRangeTableTempStart()` etc.) it
currently ignores — same values (confirmed identical in `serial-architecture-before.md`
§8), so this is a pure duplication removal, not a behavior change. The `dynamic_cast`
into `ProtocolSi3k*` stays (it's inherent to this handler being si3k-only — the
capability-query pattern doesn't cover range-table/violation-counter access today, and
introducing that is out of scope for this pass). Continues to share `SerialTransport`
with `SerialDeviceWorker` (both worker-thread, same pattern as today's shared
`SerialManager`).
**Note (flagged, not fixed):** the `12`-vs-`getRangeTableCount()==15` inconsistency found
during research is a potential *data* bug, not an architecture issue — left exactly as
today's behavior per the "don't touch data semantics without proving necessity" rule.
Flag for the user as a separate decision.

## Revision 2026-08-17: centralize into existing objects, minimize new classes

User feedback after Phase 3 shipped: prefer signals routed through existing, centralized
objects over adding several new small storage-holder classes — new classes only where a
persistent property is genuinely unavoidable for QML binding, and even then reuse an
existing object if one already fits. Applied:

- **`DeviceStatus` is dropped as a separate class.** Its properties (identity, state,
  as-reported date/time, control ranges, measure interval/start delay, timezone) move
  directly onto **`SerialProtocolDispatcher`** instead — it's already the one stable,
  main-thread, QML-registered singleton for "the current device/connection"
  (`SerialDispatcher`), already does exactly this kind of signal-proxying for every other
  `SerialManager` signal today. Adding a bounded set of cached display properties to it
  is a smaller total surface than dispatcher-plus-a-new-class, and keeps "everything QML
  knows about the current device" in one place.
- **`ReportMetadata` is dropped entirely.** Research already found that `Settings`
  (`src/core/application/settings.h`) **already declares** `companyName`/
  `responsiblePerson`/`location` `Q_PROPERTY`s (`existing-settings.md`) that are
  currently orphaned — nothing writes or reads them, while `UnifiedInfoStorage` has an
  independent, actually-used `company`/`location`/`responsible` trio that duplicates the
  same concept. Rather than adding a third home for this data, `ChartsPage.qml` and
  `StorageExportAdapter` are re-pointed at `Settings`'s existing properties, and
  `UnifiedInfoStorage`'s copies are deleted outright. This both centralizes (reuses an
  existing singleton) and fixes a pre-existing duplicate-source-of-truth bug in the same
  move.
- **`LogRepository` is kept** — log data (raw + filtered + stats + inspections) is a
  large, genuinely cohesive concern distinct from device identity/state; folding it into
  the dispatcher would recreate a mixed-purpose object, and no existing class is a
  natural fit for it.
- **`isInnerSensor`** — per the earlier decision, "left as-is" (never written, frozen at
  `true`). Since literally nothing in the app ever changes this value, the most
  storage-minimizing move consistent with "left as-is" (no behavior change either way)
  is to stop giving it a C++ backing field at all: `DisplayScreen.qml`'s
  `DeviceInfo.isInnerSensor` reference becomes a local QML constant
  (`readonly property bool isInnerSensor: true`) in that file. Same frozen value, zero
  persistent storage.
- Net new classes for the whole `UnifiedInfoStorage` removal: **one** (`LogRepository`),
  down from three. Table preset/intervals/violations already needed no new class (direct
  `Si3kRangeTableHandler` → `TableModelIntervals`/`TableModelViolations` wiring).

## Revision 2 (final, as-shipped): `DeviceStatus` reinstated, `ReportMetadata` reinstated

Two corrections to the revision above, made once implementation actually hit them:

- **`ReportMetadata` was reinstated as its own tiny class.** The plan above to reuse
  `Settings`'s orphaned properties ran into a real dependency-direction wall: `Settings`
  lives in `core`, but `services/reports` (which needs company/location/responsible for
  `StorageExportAdapter`) cannot depend on `core` without creating a
  `core → services → reports → core` cycle. `ReportMetadata` lives in `services/storage`
  instead, which `reports` already depends on. See `reportmetadata.h`'s own doc comment.
- **`DeviceStatus` was reinstated as its own class**, undoing "dropped as a separate
  class" above. Folding its properties directly onto `SerialProtocolDispatcher` (as
  planned in the first revision) was implemented, but review caught that the dispatcher
  had started accumulating exactly the "one class does connection lifecycle AND device
  parameter cache AND edit-staging AND write triggers" shape this whole refactor exists
  to eliminate — a smaller-scale repeat of `UnifiedInfoStorage`'s own mistake. Split back
  into: `SerialProtocolDispatcher` (protocol selection, connect/search/retry, operation
  triggers — unchanged from its original stated purpose) and `DeviceStatus` (identity/
  state/parameters read-model + edit-staging buffer, listening to `SerialManager`
  directly for data and to `SerialProtocolDispatcher`'s lifecycle signals for
  connected/reset). Net new classes for the whole `UnifiedInfoStorage` removal, final
  count: **three** (`DeviceStatus`, `LogRepository`, `ReportMetadata`) — the original
  first-draft number, arrived at the long way round. The lesson generalizes: a
  QML-facing cache object and an operation-orchestration object are different
  responsibilities even when there's exactly one instance of "the current device" to
  reason about — collapsing them for the sake of fewer classes is how the original god
  object came to exist in the first place.

## Replacing `UnifiedInfoStorage`: main-thread state owners (revised)

Small, single-purpose classes, each populated **only** via signals (queued
automatically since sender lives on the worker thread), each owning genuinely cohesive
state — not one god object, not five random `Global*` classes either. See
`refactoring-plan.md` for the per-field migration table.

### ~~`DeviceStatus` (new, main thread, QML singleton)~~ — SUPERSEDED, see revision above
Properties below now live directly on `SerialProtocolDispatcher` instead of a new class.
Identity + connection + last-reported operating parameters: `sn`, `fwVersion`,
`modelDevice`, `connected` (bool — a real field now, not the `modelDevice == " "`
sentinel hack), `deviceState`, `dateTime` (read-only, "as last reported by device" —
see pending-edit split below), `timezoneShift`, `measureInterval`, `startDelay`,
control ranges (read-only display, one `Q_INVOKABLE getControlRangeLower/Upper(type)`
pair, same shape as today). Populated by queued-connected slots listening to
`SerialDeviceWorker`'s read-finished signals and `SerialProtocolDispatcher`'s
`deviceFound`/`disconnected`/`failedToConnect`. The device-state-simplification logic
currently embedded in `UnifiedInfoStorage::setDeviceState` (Sleeping→
WaitingForCalibration collapsing) moves here as-is (still just a setter-local
computation, not extracted further — not in scope to redesign that specific rule, only
to relocate it out of a god object).

### Pending device-configuration edits — moved to QML, not a new C++ class
`dateTime`, control ranges, `measureInterval`, `startDelay` currently double as both
"last read value" and "value the user is about to write" in the *same*
`UnifiedInfoStorage` field (the dual-purpose-field problem, `unified-storage-analysis.md`
clusters 3/5/6). Splitting this cleanly: `DeviceStatus` holds only the read-only
"as-reported" values; `DevicePage.qml` (today's only editor of these fields, and the
Wizard's Configure step embeds `DevicePage` directly so it's covered too) holds its own
local QML properties for the in-progress edit, seeded from `DeviceStatus` when the page
loads/device connects, and passes the edited values as **arguments** to
`SerialDeviceWorker`'s write slots on "Записать настройки" — no shared mutable field,
no race, no dual purpose. This is a pure UI-state decision already natural to QML (form
fields already hold their own edit buffers in every other part of this app, e.g.
`LabeledField`'s `contents`) — not introducing a new architectural concept.

### `LogRepository` (new, main thread, QML singleton or context property)
Owns the raw log data (`m_logs`, populated via `SerialDeviceWorker::logsRead`), the
chart time-range filter window (`m_logDataStart/End` — moved here from storage since
it's UI-derived, not device data) and the resulting filtered view (`m_logsCut`), plus
statistics/violation-time-string getters (thin forwarding to the existing
`LogProcessor`, unchanged) and inspection markers. Fixes the property/signal mismatch
noted in `unified-storage-analysis.md` cluster 4 (today's `logData` property and
`logsDataChanged` signal disagree on raw-vs-cut) by giving raw and cut data clearly
separate, correctly-named properties (`logData` = raw, `filteredLogData`/`logsCut` =
filtered) rather than silently preserving the ambiguity. `setLogDataRange(from, to)`
(called by `ChartsPage.qml`'s slider, already debounced 300ms per the recent fix) moves
here unchanged in behavior.
**Why one class and not "cluster 4 here, cluster 8 there, cluster 9 elsewhere":**
clusters 4/8/9 in `unified-storage-analysis.md` are all views/derivations over the same
one dataset (the log). Splitting them into separate classes would just relocate the
god-object problem into three small ones that all need each other's data anyway — one
cohesive `LogRepository` is the correct SRP boundary here (its one responsibility is
"the device's log data, in every form the app needs to look at it"), not a loophole for
a new `GlobalState`.

### ~~`ReportMetadata` (new, main thread, small — cluster 10)~~ — SUPERSEDED, see revision above
Reuse `Settings.companyName`/`location`/`responsiblePerson` instead (already existed,
orphaned). Details below kept for the "why" (what data, who touches it).
`company`, `location`, `responsible` — pure user-entered text from `ChartsPage.qml`,
zero device-thread involvement (confirmed by research), not persisted (matches current
behavior — `UnifiedInfoStorage` didn't persist these either, don't add persistence as a
side effect of this refactor). Simplest possible migration: a `QObject` with three
`Q_PROPERTY`s and no logic.

### `TableModelIntervals` / `TableModelViolations` (kept, unchanged classes)
`UnifiedInfoStorage`'s mirror copies of preset/table/violations data
(`m_currentPreset`, `m_currentPresetIndex`, `m_currentViolations`) are **deleted, not
migrated** — research confirmed these models already hold the canonical data and do the
real work; storage was a redundant middle-man whose only live wiring
(`presetIndexChanged`) was already dead (never emitted). `Si3kRangeTableHandler`'s
`rangeTableReadFinished`/`violationCountersReadFinished` signals connect directly to
`TableModelIntervals::fillFromDeviceData`/`TableModelViolations::fillFromModel` instead
of routing through storage.

### Dead clusters — deleted, not migrated
Cluster 12 (102-specific volume/range/blockSize/controlSettings — zero live callers),
cluster 13 (`isInnerSensor` — writer never called, `DisplayScreen.qml`'s
`!DeviceInfo.isInnerSensor` toggle is permanently frozen), the dead-signal parts of
cluster 5 (`getControlFlag(index)`/`setControlFlag`, `m_temperatureControlLower/Upper`),
cluster 9's `criticalViolationFound`/`checkForExceedingViolations`/
`getIntervalViolationTime(Total)`, cluster 7's broken `DeviceInfo.InspectionDate` QML
reference and no-op `setInspectionDateFromString`. **Flagged for explicit confirmation
in `refactoring-plan.md` before deletion** — these are dead-code removals, not command/
protocol changes, but still worth a deliberate checkpoint rather than silent deletion.

### `StorageExportAdapter` → `ReportDataAdapter` (renamed, same role)
`IExportDataProvider`'s ~26-method interface is **kept exactly as-is** (redesigning it
is out of scope — flagged as a weakness in `reports-architecture.md` but not this
refactor's job). Only its single concrete implementation changes: instead of one
`UnifiedInfoStorage*`, it holds `DeviceStatus*` + `LogRepository*` + `ReportMetadata*`
and routes each of the 26 getters to whichever of the three actually owns that field
(e.g. `getSn()` → `DeviceStatus`, `getLogData()` → `LogRepository`, `getCompany()` →
`ReportMetadata`). Still a pure one-line-per-method delegation adapter, still
constructor-injected, still owned by `ApplicationContext` — same shape research flagged
as worth keeping, just pointed at three small sources instead of one big one.

### `DataBridge` (kept, unchanged class, re-pointed)
Already push-based/cached (the good pattern per `reports-architecture.md`). Its
`onLogDataReady`/`onControlRangeReady`/`onInspectionsReady` slots get connected to
`LogRepository`/`DeviceStatus` signals instead of `UnifiedInfoStorage`'s — no change to
`DataBridge` itself.

## Threading summary (the actual fix)

```
Worker thread                          Main thread
──────────────                          ───────────
SerialTransport                         SerialProtocolDispatcher (kept)
SerialDeviceWorker  ──typed signal──►   DeviceStatus / LogRepository (NEW)
DeviceDiscovery                            queued automatically (cross-thread,
Si3kRangeTableHandler                      sender/receiver on different threads,
                                            Qt's default AutoConnection already
                                            queues this correctly — no manual
                                            invokeMethod needed for *signals*,
                                            only for *calling into* the worker)
```
No object that lives on the worker thread is ever registered as a QML singleton or
exposes a `Q_PROPERTY` QML binds to directly — the single biggest hazard identified in
`unified-storage-analysis.md` ("Threading — the central hazard") is structurally
impossible after this split, not just fixed by convention. The one existing
QML-registered worker-thread object (`Si3kTableManager`, flagged in
`serial-architecture-before.md` §1 as "fragile by construction" even though currently
harmless) should also be reconsidered — see `refactoring-plan.md`.

The one remaining direct, unmarshalled cross-thread call
(`DevicePage.qml:394`, `SerialDispatcher.manager.writeAllSettings()`) is fixed by
routing it through the dispatcher's existing queued-invoke wrapper pattern instead of
reaching `.manager` directly — `SerialProtocolDispatcher` gains a
`Q_INVOKABLE applyDeviceSettings(...)` that wraps the call, matching every other
dispatcher method.
