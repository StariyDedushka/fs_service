# Architecture — before the refactor (synthesis)

Overview map only — for field-level and file:line detail, read the four docs this
synthesizes: `unified-storage-analysis.md`, `serial-architecture-before.md`,
`reports-architecture.md`, plus the pre-existing `architecture.md`/`device-flow.md`.

## Module/thread map

```
Main thread                              Worker thread (m_serialThread)
────────────                             ──────────────────────────────
ApplicationContext (composition root)
  │
  ├─ UnifiedInfoStorage ◄──────────────── SerialManager (raw ptr, no marshalling!)
  │     "DeviceInfo" QML singleton           owns QSerialPort, active AbstractSerialProtocol
  │     35+ properties, god object            reads/writes call m_storage->setX() directly
  │
  ├─ SerialProtocolDispatcher ──queued──► SerialManager (correctly marshalled here)
  │     "SerialDispatcher" QML singleton     Si3kRangeTableHandler (dynamic_cast into
  │     owns discovery retry state machine    ProtocolSi3k, bypasses SerialManager's
  │     owns protocol factory registry        read/write slots, duplicates its EEPROM consts)
  │
  ├─ TableModelIntervals/Violations ◄────► UnifiedInfoStorage (bidirectional!)
  │     QAbstractTableModel, QML models      storage→model via presetIndexChanged (dead
  │                                          signal, never fires) + direct setData() write-back
  │
  ├─ ExportManager (registry+facade) ◄──── StorageExportAdapter (pull, IExportDataProvider)
  │     ExporterSignalProxy (stable QML       ◄── UnifiedInfoStorage (26-method pull-through)
  │     target across active-exporter swap)
  │
  └─ DataBridge (push-based, cached) ◄──── UnifiedInfoStorage signals (logsDataChanged etc.)
        feeds Chart.js via QWebChannel        + SerialProtocolDispatcher signals directly

QML (10+ files) ──property bindings──► UnifiedInfoStorage "DeviceInfo" (main hazard surface)
QML ──direct method call, UNMARSHALLED──► SerialManager (DevicePage.qml:394, writeAllSettings())
```

## The core anti-pattern, illustrated

```
SerialManager (worker thread)
   │  m_storage->setSn(...) / setDeviceState(...) / setControlRange(...) / setLogData(...)
   │  — plain synchronous C++ calls, NOT signals, NO Qt::QueuedConnection
   ▼
UnifiedInfoStorage (main thread)          ◄─── QML reads DeviceInfo.sn etc. concurrently
   │  35+ Q_PROPERTY fields: device data,       (real, live race — not theoretical, see
   │  UI filter state, report metadata,          unified-storage-analysis.md "Threading")
   │  dead fields, all mixed together
   ▼
Everyone: TableModelIntervals, StorageExportAdapter, DataBridge, ~10 QML files
```

versus the pattern already proven to work well elsewhere in this same codebase
(`reports-architecture.md`):
```
SerialProtocolDispatcher ──Qt::QueuedConnection──► itself (proxies SerialManager's
                                                      signals correctly, thread-safe)
ExportManager ──setActiveTable(id)/setActivePdf(id)──► swaps registered instance
ExporterSignalProxy.connectTo(current) ──► gives QML one stable rebindable target
```
This second pattern (registry + facade + stable signal proxy + queued signals) is the
template the redesign should generalize to the serial/protocol layer — see
`reports-architecture.md`'s "Patterns worth copying" and `serial-architecture-after.md`.

## `UnifiedInfoStorage` — what it actually is

Not just "a data store" — a 35+ field god object mixing five genuinely different
categories of state (see `unified-storage-analysis.md` for the full per-field
breakdown):

1. **Real device data** (sn, fw, model, state, date/time, control ranges, log data,
   inspections) — written unmarshalled from the worker thread. ~7 of 13 clusters.
2. **Dual-purpose fields** (date/time, control ranges, measure interval/start delay) —
   simultaneously "last value read from device" AND "pending edit staged for the next
   write" using the *same field*, a real semantic collision.
3. **App-level/UI-derived state that doesn't belong here at all** — the chart's log
   time-range filter (`m_logDataStart/End`, `m_logsCut`), report metadata
   (company/location/responsible — zero device-thread involvement, pure QML user input).
4. **Presentation logic embedded in a data class** — Russian pluralized
   duration-string formatters, six near-duplicated helper functions, device-state
   simplification logic baked into a setter.
5. **Confirmed dead code — roughly a third of the public surface**: 102-specific fields
   (volume/range/blockSize/controlSettings) with zero callers, `isInnerSensor` never
   wired to a writer, `presetIndexChanged`/`tableIntervalsDataModelChanged` signals that
   never fire, `criticalViolationFound`/`checkForExceedingViolations` dead, a broken QML
   reference (`DeviceInfo.InspectionDate`, property doesn't exist), a no-op
   `Q_INVOKABLE setInspectionDateFromString`.

## `SerialManager` — the other god object

29 public methods/slots spanning 6+ unrelated responsibility categories (full table in
`serial-architecture-before.md` §3): port lifecycle, raw I/O, baud-rate negotiation,
device identification, per-field device reads (11 slots), per-field device writes (5
slots) — each read/write slot *also* does the storage write inline, so "parse device
response" and "persist to app state" are fused in every single slot body.
`readLogs()` alone does five unrelated jobs in one method (transport, baud negotiation,
protocol parsing, an inspection-gap-detection heuristic, storage write).

`SerialProtocolDispatcher` is mostly-thin (proxies ~15 signals mechanically) but does
hold two genuine responsibilities that need a home in any split: the discovery/retry
state machine (`m_pendingProtocols`, `searchNextProtocol`, `connectWithRecovery`) and
the protocol factory registry — plus a direct `UnifiedInfoStorage` write on
disconnect/failure (a second cross-cutting concern beyond routing). **Not safely
deletable outright** — see `serial-architecture-before.md` §5 conclusion.

`Si3kRangeTableHandler` is not a separate concern today — it `dynamic_cast`s into
`ProtocolSi3k`, calls `SerialManager::requestData()`/`sendCommands()` directly
(bypassing every read/write slot), and hardcodes EEPROM addresses that duplicate
`ProtocolSi3k`'s own accessors (with a latent 12-vs-15 count mismatch, not touched by
this refactor — protocol semantics, flagged not fixed).

`AbstractSerialProtocol` is almost entirely pure virtual (only range-table and
violation-counter method groups get non-pure base defaults) — 102/212 must stub things
like control flags even where the concept barely applies ("заглушка" in source
comments). A capability-query pattern (`supportsControlFlags()` etc.) already exists and
is the main thing preventing `dynamic_cast`-branching everywhere except inside
`Si3kRangeTableHandler`, which ignores it.

Command framing (`F0 EA E5 CMD D1 D2 CS`) and the checksum formula are **byte-identical
across all three protocols**, currently hand-duplicated 3× — safe to consolidate
(architecture only, zero byte-output change, see `data-integrity.md`).

## `reports`/`ExportManager` — the reference pattern

Already documented in full in `reports-architecture.md`. In one line: registry+facade
(`ExportManager`) + adapter (`StorageExportAdapter`, pull-based — its *shape* is worth
copying, its *pull-from-god-object* realization is not) + a signal proxy
(`ExporterSignalProxy.connectTo()`) that gives QML one stable target across polymorphic
instance swaps. `DataBridge` (push-based, cached, event-driven) is a *better* existing
model for the new serial layer to imitate than `StorageExportAdapter` is.

## Consumers of `UnifiedInfoStorage` (who needs to be migrated)

- **QML** (main thread, property bindings — the largest migration surface):
  `MainPage.qml`, `DevicePage.qml`, `ChartsPage.qml`, `DisplayScreen.qml`,
  `WizardStepSummary.qml` (+ `WizardStepConfigureDevice.qml` transitively via embedded
  `DevicePage`), `TableIntervals.qml`/`TableViolations.qml` (via `tableIntervals`/
  `tableViolations` context properties, not `DeviceInfo` directly — lower priority).
- **C++**: `TableModelIntervals`/`TableModelViolations` (bidirectional), `SerialManager`
  (writer), `Si3kRangeTableHandler` (writer via signals, correctly queued),
  `SerialProtocolDispatcher` (writer, disconnect/failure reset),
  `StorageExportAdapter` (reader only), `DataBridge` (reader, already push-based —
  easiest consumer to re-point).

## What's next

See `serial-architecture-after.md` (target design) and `refactoring-plan.md` (phased
migration, per-cluster old→new ownership table, order of operations, risk notes).
