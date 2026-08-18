# Refactoring plan — phased execution

**COMPLETE as of the end of this refactor — see `task-state.md` for the final,
as-shipped shape.** The steps below were followed in spirit, not literally: `SerialManager`
was rewritten in place rather than renamed to `SerialDeviceWorker`, `DeviceDiscovery`
was not split out (dispatcher's existing search/retry logic was judged sufficient), and
`DeviceStatus` briefly got folded into `SerialProtocolDispatcher` mid-refactor before
being split back out into its own class once that started reproducing the same
read/write-method sprawl this refactor exists to remove. The numbered steps are kept
below as a historical record of the intended order, not as remaining work.

Read `architecture-before.md` + `serial-architecture-after.md` first. This is the
concrete step order, migration table, and checkpoints. Update this file (not just
`task-state.md`) whenever the plan changes — it's the working checklist.

## Order (adapted from the user's suggested 15 steps to this codebase's actual shape)

1. ~~Research~~ — done (`architecture-before.md`, `unified-storage-analysis.md`,
   `serial-architecture-before.md`, `reports-architecture.md`, `data-integrity.md`).
2. ~~Design~~ — done (`serial-architecture-after.md`, this file).
3. ~~**`SerialTransport`**~~ — **done.** New `serialtransport.h/.cpp`: owns `QSerialPort`,
   every raw I/O primitive (`requestData`/`sendCommands`/`splitCommands`/open/close/
   baud/clear/flush/portNumber), a real `errorOccurred` signal (finally giving the
   previously-dead `handlePortError` stub a live path — not consumed anywhere yet,
   just logged, full wiring is step 14). `SerialManager` keeps its own
   `requestData`/`sendCommands`/`splitCommands` methods with identical signatures
   (critical: `Si3kRangeTableHandler` calls these directly) — their bodies now delegate
   to `m_transport`. Every read/write slot's protocol-building/parsing body is
   byte-for-byte unchanged. Deleted `handlePortError` (was a fully-commented-out dead
   stub, superseded by `SerialTransport`'s real error signal) and `handleReadyRead`
   (confirmed dead — declared, empty body, never connected to any signal). Added to
   `src/services/serial/CMakeLists.txt`. Build clean, runtime log clean
   ("Initialized COM port" confirms the new transport initializes correctly).
4. **`SerialDeviceWorker`** — rename+slim `SerialManager`: keep every read/write slot's
   protocol call unchanged, replace `m_storage->setX()` with `emit xRead(value)`
   (adding payloads to the currently-bare signals per `serial-architecture-after.md`).
   `UnifiedInfoStorage` still exists at this point — **temporarily** keep it as a signal
   *consumer* (connect the new signals into the old setters) so the app stays fully
   working while consumers migrate one at a time in step 6. Build+smoke-test.
5. **`DeviceDiscovery`** extraction from `autoSearchComPorts`/`identifyDevice`; dispatcher
   updated to call it instead of `SerialManager` directly for scanning. Build+smoke-test.
6. **New state owners**: `DeviceStatus`, `LogRepository`, `ReportMetadata`. Wire them to
   the new signals from step 4 **in parallel with** `UnifiedInfoStorage` (both populated,
   QML still reads the old `DeviceInfo` singleton) — this is the safest way to verify the
   new objects receive correct values before any QML file is touched. Build+smoke-test.
7. **Migrate consumers**, cluster by cluster, cleanest first (matches
   `unified-storage-analysis.md`'s own risk ordering):
   - `ReportMetadata` (cluster 10) — zero threading concern, 1 QML file
     (`ChartsPage.qml`, 3 field bindings).
   - `DataBridge` re-pointed to `LogRepository`/`DeviceStatus` signals — already
     push-based, no QML change needed at all.
   - `StorageExportAdapter` → `ReportDataAdapter` — C++ only, no QML change.
   - `TableModelIntervals`/`TableModelViolations` — delete storage's mirror, repoint
     `Si3kRangeTableHandler` signals directly. C++ only.
   - `DeviceStatus`-backed QML consumers: `MainPage.qml`, `DevicePage.qml`,
     `ChartsPage.qml` (remaining fields), `DisplayScreen.qml`,
     `WizardStepSummary.qml`. Largest surface — do one file at a time, build+launch
     after each.
   - `LogRepository`-backed QML consumers: `ChartsPage.qml`'s slider/label (already
     recently reworked — just re-point the property source), `DataBridge` (done above).
8. **Pending-edit state → QML-local** in `DevicePage.qml` (dateTime/control-range/
   interval/delay edit buffers) — do this alongside its `DeviceStatus` migration in
   step 7, not as a separate pass (they're the same file, same change window).
9. **Delete `UnifiedInfoStorage`** once every consumer from step 7 is confirmed migrated
   (grep for zero remaining references to `UnifiedInfoStorage`/`DeviceInfo.` outside of
   deleted code). Remove its CMakeLists entry, its QML singleton registration, its
   constructor-injection into `SerialManager`/`Si3kRangeTableHandler`/
   `SerialProtocolDispatcher`.
10. **Dead-code deletions** (clusters 12/13, dead signals/fields flagged in
    `serial-architecture-after.md`) — separate, clearly-labeled commit/step, easy to
    revert independently if something turns out not to be as dead as research found.
11. **`Si3kRangeTableHandler` cleanup** (use `AbstractSerialProtocol` accessors instead
    of duplicated constants) — isolated, byte-output-identical change, verify with a
    before/after comparison per `data-integrity.md`.
12. **`buildCommand`/`calculateChecksum` consolidation** (3× duplication → shared base) —
    isolated, byte-output-identical, do last since it's the highest-symbol-count touch
    across all three protocol files and benefits from everything else already being
    stable.
13. **Fix the one direct cross-thread QML call** (`DevicePage.qml:394`) via a new
    `SerialProtocolDispatcher::applyDeviceSettings(...)` wrapper.
14. **Wire up `SerialTransport::errorOccurred`** to something real (log + a
    `connectionLost()` signal surfaced to `DeviceStatus.connected`) — closes the
    `handlePortError` dead-stub gap flagged in `serial-architecture-before.md` §7 as the
    likely cause of the unexplained device-loss tail from the earlier baud-rate bug
    session. Do this once the rest of the split is stable, since it's a genuine new
    capability (mid-session disconnect detection), not present at all today — flag to
    the user as a behavior *addition*, not just a refactor, before enabling it.
15. **Final architectural review + report** per the task's §30/§31.

Each numbered step = its own build + `QT_QPA_PLATFORM=wayland ./fs_service` smoke test +
log check before moving to the next. No hardware in this environment — every device-
touching path can only be verified by (a) code inspection against `data-integrity.md`,
(b) the app launching/running without crashing/without new QML warnings, since actual
device I/O can't be exercised here. **Flag this limitation explicitly in the final
report** — the user should test against real hardware before trusting this in
production, especially steps 3-5 and 11-12 which touch the I/O path most directly.

## Per-cluster migration table (from `unified-storage-analysis.md`)

| Cluster | Old owner | New owner | Risk |
|---|---|---|---|
| 1 Identity | UnifiedInfoStorage | `DeviceStatus` | Low — read-only, well-isolated |
| 2 Device state | UnifiedInfoStorage | `DeviceStatus` | Low |
| 3 Date/time/timezone | UnifiedInfoStorage (dual-purpose) | `DeviceStatus` (read) + `DevicePage.qml` local (pending edit) | Medium — must not lose the write-back-to-device flow |
| 4 Log data raw+filtered | UnifiedInfoStorage | `LogRepository` | Medium — property/signal mismatch fix must not change what data flows where |
| 5 Control ranges/flags | UnifiedInfoStorage (dual-purpose) | `DeviceStatus` (read) + `DevicePage.qml` local (pending edit) | Medium, same as cluster 3 |
| 6 Interval/start delay | UnifiedInfoStorage (dual-purpose) | `DeviceStatus` (read) + `DevicePage.qml` local (pending edit) | Medium |
| 7 Inspection dates | UnifiedInfoStorage | `LogRepository` | Low, but see flag below (broken QML paths) |
| 8 Statistics | UnifiedInfoStorage (computed) | `LogRepository` (thin forward to `LogProcessor`) | Low |
| 9 Violation/norm strings | UnifiedInfoStorage (computed) | `LogRepository` | Low |
| 10 Company/location/responsible | UnifiedInfoStorage | `ReportMetadata` | Very low |
| 11 Preset/intervals/violations | UnifiedInfoStorage (mirror) | delete — already owned by `TableModelIntervals`/`Violations` | Low |
| 12 102-specific dead fields | UnifiedInfoStorage | delete | None (dead) — confirm with user first |
| 13 isInnerSensor | UnifiedInfoStorage | delete | None (dead) — `DisplayScreen.qml` reference removed too |

## Decisions (confirmed by user, 2026-08-17)

1. **Delete confirmed-dead code** — clusters 12/13's dead parts, dead signals
   (`presetIndexChanged`, `tableIntervalsDataModelChanged`, `criticalViolationFound`,
   `checkForExceedingViolations`, `getIntervalViolationTime(Total)`,
   `getControlFlag(index)`/`setControlFlag`, `m_temperatureControlLower/Upper`). Confirmed
   — delete outright during step 10, don't migrate.
2. **Fix the inspection-date feature** — but scoped to the *architecture/UI* side only,
   not the protocol write itself. Root cause investigated:
   `buildWriteInspectionCommand(shift)` (all 3 protocols) builds
   `buildCommand(getWriteInspectionCommand(), 0, getInspectionEepromStart()+shift)` — it
   **never encodes any date value**; `data1` is hardcoded `0`. It's an existing device
   operation (write zero across the inspection EEPROM region) already fired
   unconditionally inside `writeAllSettings()` today, regardless of what's typed in the
   UI. This is existing protocol behavior — **not changed** by this fix (would require
   inventing new command encoding with no device documentation to verify against, exactly
   what `data-integrity.md` says to stop and not do unilaterally). What *is* fixed
   (architecture-only): `DevicePage.qml`'s binding to a property that doesn't exist
   (`DeviceInfo.InspectionDate`, commented out in the header, always `undefined` today)
   gets a real backing property on `LogRepository` populated from the actually-read
   `m_inspectionDates`; the no-op `setInspectionDateFromString` Q_INVOKABLE becomes a
   real method that stores the typed value as local pending-edit state (consistent with
   how every other dual-purpose field is being split) instead of silently doing nothing —
   honest UI state even though, as today, editing this field doesn't change what
   `writeInspectionDate()` sends. Flagged prominently in the final report as a
   pre-existing protocol-level gap the user should verify against device documentation
   separately if per-value inspection dates are actually wanted.
3. **`isInnerSensor` — left exactly as-is.** Not deleted, not fixed. Migrated to
   `DeviceStatus` preserving its exact current (inert, permanently-`true`, never written)
   behavior. `DisplayScreen.qml`'s reference stays unchanged.
4. **Reconnect/multi-device-per-session — confirmed, implement properly.** User's
   framing: a session may see multiple *different* devices connect one after another
   (not just the same device reconnecting), so this isn't only about detecting a
   mid-session drop — the state reset between devices must be complete and correct.
   Implement step 14 (`SerialTransport::errorOccurred` wired to a real
   `connectionLost()`/`DeviceStatus.connected` update) **and** double-check every
   `DeviceStatus`/`LogRepository` field that must reset to a clean slate on disconnect
   (not just `modelDevice`/`deviceState` as today's `SerialProtocolDispatcher::
   onDisconnected()` does — also identity fields, control ranges, log data, inspection
   data) before the next device's data arrives, so a second device's `deviceFound` can't
   observe stale data from the first.
5. **`Si3kTableManager` — tighten, don't just leave fragile.** Confirmed via
   `grep -rn "Si3kTableManager" src/ui/qml/*.qml` — **zero direct QML references**
   anywhere; every real access already goes through `SerialDispatcher.preloadTableData()`/
   `writeDataToTable()`/`readViolationCounters()`. Decision: **stop registering
   `Si3kRangeTableHandler` as a QML singleton entirely** — it becomes a pure C++
   worker-thread object, reachable only through `SerialProtocolDispatcher`'s existing
   wrapper methods, matching how `SerialDeviceWorker` itself is never QML-exposed
   directly post-refactor either. Zero QML files need editing for this specific change
   (confirmed no direct references to update).

## Verification per step (data integrity)

For every step touching `SerialDeviceWorker`/`SerialTransport`/protocol files: diff the
function body before/after. If a `build*Command`/`parse*` function's logic is
byte-identical (only the surrounding class/file moved, or a `m_storage->setX()` line
was replaced with an `emit`), that's the pass bar — cross-check against
`data-integrity.md`'s exact file:line inventory before and after each step.

No hardware access in this environment — build success + clean runtime log (no new QML
warnings, no crashes) is the only automated signal available; real device verification
is the user's responsibility before deploying this.
