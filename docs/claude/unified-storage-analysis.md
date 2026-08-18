# UnifiedInfoStorage — Field-by-Field Map (pre-refactor analysis)

Source: `src/services/storage/unifiedinfostorage.h` (282 lines) / `.cpp` (729 lines).
Goal of this doc: let a later phase migrate every field to proper ownership without
re-deriving this from source. Read `architecture.md` / `device-flow.md` first for the
broader picture; this doc only covers `UnifiedInfoStorage` itself and its call sites.

## Ownership / lifecycle (today)

- Created by `ApplicationContext::ApplicationContext()`: `m_unifiedStorage = new
  UnifiedInfoStorage(this)` — parented to `ApplicationContext`, **lives on the main/QML
  thread**.
- `QML_ELEMENT` in the header, but not `QML_SINGLETON` — registered manually as a
  singleton **instance** in `ApplicationContext::initializeQmlTypes()`:
  `qmlRegisterSingletonInstance("fs_service.Storage", 1, 0, "DeviceInfo", m_unifiedStorage)`.
  QML always refers to it as `DeviceInfo`.
- Constructed with its own `LogProcessor` (`m_processor`, `std::make_unique` in ctor);
  `setLogProcessor()` exists to swap it (used only in tests/nowhere in prod code found).
  All statistics/violation-time getters delegate to `m_processor->calculate*(m_logs, …)`
  — i.e. **not cached**, recomputed from `m_logs` (the full, unfiltered log) on every
  QML property read.
- **Writers found, by class:**
  - `SerialManager` (worker thread, see below) — the overwhelming majority of writes;
    device-parsed values land here directly via `m_storage->setXxx(...)` with **no
    thread-marshalling** (no `QMetaObject::invokeMethod`, no queued connection) — see
    Threading section.
  - `TableModelIntervals` — `setTableIntervalsData()` (sync back after in-UI edits) and
    `setTableIntervalsDataIndex()` (main thread, safe).
  - `Si3kRangeTableHandler` (worker thread) — connected via signals
    (`rangeTableReadFinished`→`setTableIntervalsData`, `violationCountersReadFinished`→
    `setViolationsTable`), both `Qt::QueuedConnection` in `ApplicationContext`, so these
    two are properly marshalled.
  - `SerialProtocolDispatcher::onDisconnected()` — dispatcher lives main thread, invoked
    from `SerialManager::disconnected` via explicit `Qt::QueuedConnection` (safe) —
    resets `deviceState`/`modelDevice` to empty on disconnect.
  - QML (`DevicePage.qml`, `ChartsPage.qml`) — direct property writes
    (`DeviceInfo.location = …`, `DeviceInfo.measureInterval = …`) and
    `Q_INVOKABLE` calls (`setControlRange`, `setDateTimeFromString`, …) — always main
    thread, safe.
  - `StorageExportAdapter` — **read-only**, never writes.
  - `ApplicationContext` itself — never calls setters directly, only wires signals/slots.
  - `sdreader.cpp/.h`, `exportdispatcher.cpp` reference `UnifiedInfoStorage` but are
    **excluded from their CMakeLists** (commented out) — dead code, not built, ignore.
- `TableModelIntervals`/`TableModelViolations` both hold a raw `UnifiedInfoStorage*` and
  read/write it directly (not through signals only).

## Threading — the central hazard

`SerialManager` (and `Si3kRangeTableHandler`) run in `m_serialThread`
(`ApplicationContext::initSerialManager`). `UnifiedInfoStorage` lives on the main thread.
**`SerialManager` holds a raw `UnifiedInfoStorage* m_storage` and calls its setters
directly** (`m_storage->setSn(...)`, `setDeviceState`, `setControlRange`, `setLogData`,
etc. — see full call list in `serialmanager.cpp` lines ~186–785) — these are ordinary
C++ method calls, **not signals**, so they execute synchronously on the worker thread,
mutating plain (non-atomic, non-mutex-protected) member fields and calling
`emit xChanged()` from the worker thread. Qt Q_PROPERTY/NOTIFY does work cross-thread
for *notification delivery* (queued to the QML/GUI thread automatically since receiver
lives on a different thread with an event loop) but the **write itself races** with any
concurrent read of the same field from QML on the main thread — e.g. QML evaluating
`DeviceInfo.sn` binding while `SerialManager::readSerialNumber()` is mid-`setSn()` on the
worker thread. This is a real, live race for **every field SerialManager writes**
(effectively all of cluster 1–7, 9–10 below), not merely a theoretical concern — it's the
single biggest hazard this whole class embodies, and the refactor should put a real
thread boundary (invokeMethod/queued-signal marshalling) between "device data as parsed"
and "device data as read by QML," which today's raw-pointer/direct-call pattern doesn't
provide at all.

`SerialProtocolDispatcher` (main thread) demonstrates the *correct* pattern for reaching
into `SerialManager`: everything is wrapped in `QMetaObject::invokeMethod(...,
Qt::QueuedConnection)`. `UnifiedInfoStorage` has no equivalent wrapper — it relies on
`SerialManager` calling into it directly, in the wrong direction thread-safety-wise.

---

## Cluster 1 — Device identity (`sn`, `modelDevice`, `fwVersion`)

- **Fields**: `QString m_serialNumber` (prop `sn`, no WRITE), `QString m_modelDevice`
  (prop `modelDevice`, no WRITE), `QString m_fwVersion` (prop `fwVersion`, no WRITE).
- **Writers**: `SerialManager::readSerialNumber()`→`setSn()`,
  `readFirmwareVersion()`→`setFwVersion()` (both worker thread, after parsing protocol
  response). `modelDevice` set in two places: `SerialManager::identifyDevice()` (or
  similar, worker thread, on handshake success) via `setModelDevice(deviceType)`, and
  `SerialProtocolDispatcher::onDisconnected()` resets it to `" "` (single space) — main
  thread but see connection-type caveat above.
- **Readers**: QML property bindings — `WizardStepSummary.qml` (sn, modelDevice,
  fwVersion), `DevicePage.qml` (`sn`, `fwVersion`, and `modelDevice` used *extensively*
  as a per-device-type UI gate: `=== "si3k"`, `=== "212"`, `!== "212"`, `!== "si3k"` —
  drives visibility of ~8 different form sections), `MainPage.qml` (`modelDevice` for
  connect-button state + export gating). `StorageExportAdapter::getSn/getModelDevice`
  (report generation, main thread, after `logsReadFinished`).
- **NOTIFY**: `snChanged()`, `fwVersionChanged()`, `activeDeviceChanged(QString)` (for
  `modelDevice`, odd naming mismatch) — none explicitly `connect()`-ed in C++; consumed
  only via QML's automatic property-binding subscription.
- **Semantics**: genuine device data (sn/fw parsed from device), except the
  disconnect-reset of `modelDevice` to `" "` which is app-level "no device" sentinel
  state (a magic string, not `QString()`/null — worth normalizing).
- **Candidate new owner**: a `DeviceIdentity` value emitted by `SerialManager`
  (`deviceIdentified(sn, fw, model)` signal or similar) — `modelDevice`'s dual duty as
  both "device model" and "is a device connected" sentinel should probably split into a
  proper connection-state field owned by `SerialProtocolDispatcher`/connection manager.

## Cluster 2 — Device state (`deviceState`)

- **Fields**: `Device::DeviceState m_deviceState` (prop `deviceState`, READ only), `
  m_devicePrevState` (no Q_PROPERTY, commented-out getter `getDevicePrevState()`).
- **Writers**: `SerialManager::readDeviceState()` parses state+prevstate then calls
  `m_storage->setDeviceState(state, prevState)` (worker thread). Setter *recomputes* a
  simplified mode (`WaitingForCalibration` if either raw state is `Sleeping`, else
  `Measurement`) — business logic embedded in the storage setter itself, not just
  storage. `SerialProtocolDispatcher::onDisconnected()` resets to `(Device::NOP,
  current)` (main thread).
- **Readers**: `MainPage.qml` (`DeviceInfo.deviceState`, drives connect/download UI
  state).
- **NOTIFY**: `deviceStateChanged()` — QML binding only.
- **Semantics**: device data, but the Sleeping→WaitingForCalibration collapsing logic is
  UI/business-rule derivation baked into the setter — should move to whoever owns
  "current operating mode" rather than staying in raw storage.
- **`m_devicePrevState`**: written but its only reader is inside the same setter
  (`state == Sleeping || prevState == Sleeping`) — not separately exposed. Effectively
  dead as a standalone field once the setter's logic is relocated.
- **Candidate new owner**: `SerialManager`/`SerialProtocolDispatcher` exposing
  `deviceState` directly as its own property, or a small `DeviceStateTracker`.

## Cluster 3 — Date/time & timezone

- **Fields**: `QDateTime m_dateTime` (prop `dateTime`, R/W), `uint m_timezoneShift` (prop
  `timezoneShift`, R/W).
- **Writers**: `SerialManager::readDateTimeFromDevice()`→`setDateTime()`,
  `readTimezone()`→`setTimezone()` (worker thread, parsed from device). QML/user edits:
  `DevicePage.qml` calls `setDateTimeFromString()`, `setDateTimeNow()` (main thread, for
  the *write-to-device* flow — user picks a new date/time before clicking "Записать
  настройки"). Storage also has unused/orphaned `setDate()`/`setTime()` (emit
  `dateChanged()`/`timeChanged()`, no QML/C++ caller found) — likely dead, superseded by
  `setDateTimeFromString`.
- **Readers**: `DevicePage.qml` (`dateTime`, `timezoneShift` — display + editing),
  `DisplayScreen.qml` (`dateTime` for live clock display), `SerialManager::writeDateTime()`
  reads `m_storage->getDateTime()` back out to build the write command (worker thread
  reading a value that may have just been set from the main thread — another race, in
  the write direction).
- **NOTIFY**: `dateTimeChanged()`, `timezoneChanged()`, plus dead `timeChanged()`/
  `dateChanged()`.
- **Semantics**: dual-purpose — `dateTime` is both "device's current reported time" (read
  path) *and* "pending time to write to device" (edit path) using the **same field**, a
  real semantic collision. Split into a read-only `deviceReportedDateTime` vs. an
  editable `pendingDateTime`.
- **Candidate new owner**: `SerialManager` owns the reported value; a
  `DeviceConfigDraft`/`DevicePage`-local model owns the pending edit.

## Cluster 4 — Log data (raw / filtered)

- **Fields**: `QVector<Data::LogPoint> m_logs` (prop `logData`, READ-only — **getter
  returns `m_logs`, the full/raw log, not the filtered `m_logsCut`**), `m_logsCut`
  (no Q_PROPERTY — only reachable via the `logsDataChanged` **signal payload**, which
  carries `m_logsCut`), `long m_logStartTime`/`m_logEndTime` (log's absolute time
  bounds, no direct Q_PROPERTY, exposed only as formatted strings), `double
  m_logDataStart`/`m_logDataEnd` (0..1 fractional filter window, no Q_PROPERTY at all).
- **Note the property/signal mismatch**: `logData` Q_PROPERTY getter and the
  `logsDataChanged` signal disagree on which vector they represent (full vs. cut) — any
  QML code doing `DeviceInfo.logData` gets the *unfiltered* log, while anything listening
  to `onLogsDataChanged` gets the *filtered* one. No current QML file was found reading
  `logData` directly (only `DataBridge::onLogDataReady` consumes the signal), so this is
  latent rather than actively wrong today, but must not be papered over silently in the
  migration.
- **Writers**: `SerialManager::readLogs()` → parses raw bytes via
  `m_protocol->parseLogs()` → `m_storage->setLogData(logs)` (worker thread). `setLogData`
  internally: decompresses via `LogProcessor`, calls `setLogTimePeriod()` (sets
  start/end, emits `logsTimePeriodChanged`), scores records against current control
  ranges, scores inspection points, then `updateFilteredLogs()` (rebuilds `m_logsCut`
  from `m_logDataStart/End`, emits `logsDataChanged(m_logsCut)` +
  `logsStartTimeChanged`/`logsEndTimeChanged` with the *cut* start/end strings).
  `setLogDataRange(from, to)` — written by `ChartsPage.qml`'s range slider (debounced
  300ms), main thread, only touches `m_logDataStart/End` + `updateFilteredLogs()`.
- **Readers**: `DataBridge::onLogDataReady` (via `logsDataChanged` connection, feeds
  Chart.js). `StorageExportAdapter::getLogData()` → `m_storage->getLogData()` returns the
  **full unfiltered** `m_logs` for report generation (reports always use full log,
  independent of the chart's UI filter — confirmed intentional-looking given the
  property getter). `ChartsPage.qml` reads `getLogsStartTime()/getLogsEndTime()`
  (Q_INVOKABLE, absolute epoch seconds) to initialize its slider, and
  `logCutStartTime`/`logCutEndTime` string properties for the "Применено: X – Y" label.
- **NOTIFY**: `logsDataChanged(QVector<LogPoint>)` (connected: `DataBridge`), `
  logsStartTimeChanged(QString)`/`logsEndTimeChanged(QString)` (QML binding only, also
  reused for both the raw log-start/end-time props AND the cut-start/cut-end props —
  another signal-name/property overload wrinkle: `logStartTime` and `logCutStartTime` are
  two *different* properties but share one NOTIFY signal), `logsTimePeriodChanged()`
  (connected: `ChartsPage.qml` resets its slider to 0..1 on new data).
- **Semantics**: `m_logs`/parsing = pure device data. `m_logDataStart/End` (chart filter
  window) and `m_logsCut` (derived) = app-level UI state — should not live next to raw
  device data at all.
- **Candidate new owner**: `SerialManager`/a `LogRepository` owns `m_logs` (raw, device
  data). A `ChartsPage`-scoped or `DataBridge`-owned filter-window state owns
  `m_logDataStart/End`/`m_logsCut` — this is exactly the kind of "app-level derived/UI
  state" that shouldn't be in the device-data store.

## Cluster 5 — Control ranges & control flags

- **Fields**: `QMap<Sensors::ReadingType, std::pair<int,int>> m_currentRanges` (backing
  for `getControlRangeLower/Upper(type)`, no single Q_PROPERTY — per-type accessors
  only), `uint8_t m_controlFlags` (backing `getControlFlags()`/`getControlFlag(index)`,
  no Q_PROPERTY). Dead: `int m_temperatureControlLower/Upper` — declared, **never read
  or written anywhere**, confirmed via full-file grep; pure dead fields.
- **Writers**: `SerialManager::readControlRange()`/`updateAllData()` →
  `setControlRange(type, lower, upper)` per sensor type (worker thread, parsed from
  device — for 102 embedded in the log block since `integratedControlRange()==true`; for
  212/si3k a separate read). `readControlFlags()`→`setControlFlags(flags)` (102 only,
  worker thread). QML/user edits: `DevicePage.qml` calls `setControlRange(type, min,
  max)` extensively (slider drags, preset buttons "2, 8"/"8, 15"/etc.) — main thread,
  same dual-purpose-field issue as `dateTime`. `SerialManager::writeControlRange()` reads
  back `getControlRangeLower/Upper(type)` to build the write command — worker thread
  reading a value possibly just edited on main thread (race, write direction).
- **Readers**: `DevicePage.qml` (`getControlRangeLower/Upper(type)` extensively, for
  every sensor tab/slider). `StorageExportAdapter::getControlRangeLower/Upper` (reports).
  `UnifiedInfoStorage::checkForViolation()` (self-contained real-time check against
  `m_currentRanges`, called from `DisplayScreen.qml`'s alarm sign).
  `getControlFlag(index)`/`setControlFlag(index,bool)` (bit-level accessors) —
  **confirmed dead, never called anywhere outside the class**; only the whole-byte
  `getControlFlags()`/`setControlFlags()` are used (by `SerialManager`, worker thread —
  and only written, never actually *read* by anything, i.e. write-only field today).
- **NOTIFY**: `controlRangesChanged(type, min, max)` (connected: `DataBridge` in
  `ApplicationContext::initConnections`).
- **Semantics**: genuine device data (the ranges as configured on-device) doubling as
  "pending edit" staging area when the user drags sliders before writing — same
  read/write collision as dateTime. `m_controlFlags` is device data but effectively
  unused/inert (write-only).
- **Candidate new owner**: split device-reported-ranges (owned by `SerialManager`) from
  a `DevicePage`-local pending-edit model; drop `getControlFlag(index)`/`setControlFlag`
  and `m_temperatureControlLower/Upper` outright (dead code, don't migrate).

## Cluster 6 — Measure interval / start delay

- **Fields**: `int m_measureInterval` (prop `measureInterval`, R/W, default `1`), `int
  m_startDelay` (prop `startDelay`, R/W, default `15`).
- **Writers**: `SerialManager::readMeasureInterval()`→`setMeasureInterval()` (also
  forces `setMeasureInterval(1)` as a fallback before the real value, worker thread),
  `readStartDelay()`→`setStartDelay()` (worker thread). QML edits:
  `DevicePage.qml`: `DeviceInfo.measureInterval = parseInt(...)`,
  `DeviceInfo.startDelay = parseInt(...)` direct property writes (main thread, pending
  edit — only si3k-gated fields shown in UI per `device-flow.md`'s noted 212 gap).
- **Readers**: `DevicePage.qml` (display + edit, si3k-only visibility),
  `StorageExportAdapter::getMeasureInterval/getStartDelay` (reports),
  `m_measureInterval` is also used **internally** by nearly every violation-time-string
  getter (`getViolationTimeString` etc.) as the per-sample time unit for computing
  durations from log point *counts* — i.e. this field doubles as a log-processing
  parameter, not just a display value. `getMeasureIntervalString()`/`getStartDelayString()`
  format via Russian pluralization helpers (`getMinutesSuffix`) — pure presentation
  logic living in storage.
- **NOTIFY**: `intervalChanged()`, `startDelayChanged()` — QML binding only.
- **Semantics**: device data (as configured) + pending-edit dual-purpose again (same
  pattern as dateTime/control ranges — user edits before "Записать настройки"). The
  string-formatting getters are pure UI presentation and should not live on the data
  owner.
- **Candidate new owner**: device-reported value owned by `SerialManager`; pending edit
  owned by `DevicePage`-local state; string formatting moved to a QML-side formatter or
  small util, decoupled from the value's owner.

## Cluster 7 — Inspection dates

- **Fields**: `QVector<Data::Inspection> m_inspectionDates` (no direct Q_PROPERTY — the
  `Q_PROPERTY(QDateTime InspectionDate …)` is **commented out** in the header; QML still
  references `DeviceInfo.InspectionDate` in `DevicePage.qml:117` — **this is dead/broken
  QML code today**, resolves to `undefined` since the property doesn't exist).
- **Writers**: `SerialManager::readInspectionDate()` parses via
  `m_protocol->parseInspectionDateTime()` then `m_storage->addInspectionDateTime(start,
  end)` (worker thread, appends — never clears, so this grows unbounded across repeated
  reads within one app session; also `m_processor->scoreInspectionPoints(m_logs,
  m_inspectionDates)` is called from `setLogData` to annotate the log with inspection
  markers).
- **Readers**: `getInspectionDateTimes()` used by `SerialManager::readInspectionDate()`
  itself (to get `getLogsStartTime()` context) and by
  `StorageExportAdapter::getInspectionDateTimes()` (reports). QML: only the
  broken `DeviceInfo.InspectionDate` reference above; `setInspectionDateFromString()` is
  `Q_INVOKABLE` but its body is **entirely commented out** (no-op) — called from
  `DevicePage.qml` on date-field edit but does nothing.
- **NOTIFY**: `inspectionDatesChanged(QVector<Inspection>)` — connected to
  `DataBridge::onInspectionsReady` in `ApplicationContext`.
- **Semantics**: device data (inspection log markers), but the QML write-path
  (`setInspectionDateFromString`) is dead code and the read-path property binding
  (`InspectionDate`) is broken — this whole area looks like an incomplete feature.
- **Candidate new owner**: `SerialManager`/log-owning class; flag the QML bug for the
  wizard/DevicePage work rather than silently preserving it — worth a decision on
  whether to actually implement or remove the inspection-date editing UI.

## Cluster 8 — Statistics (min/max/avg/median temp & humidity)

- **Fields**: none stored — `getMinTemperature/getMaxTemperature/getAverageTemperature/
  getMedianTemperature/getMin|MaxHumidity/getAverage(Weighted)Humidity` are all pure
  pass-throughs to `m_processor->calculateXxx(m_logs)`, recomputed on every call, always
  against **`m_logs` (full log), not `m_logsCut`** — i.e. these numbers do **not**
  respect the chart's time-range filter, even though they're displayed alongside it.
- **Readers**: `StorageExportAdapter` (all of them, for PDF/table reports —
  `pdfexporter212.cpp`, `pdfexportersi3k.cpp` call these via the adapter). No QML file
  found reading these properties directly.
- **NOTIFY**: none (no Q_PROPERTY NOTIFY for any of these — makes sense, they're
  READ-only computed properties with no setter to trigger on, but also means a QML
  binding on them, if any existed, would never auto-update — moot since none exist).
- **Semantics**: derived/computed from device data (not stored device data itself) —
  this is the class acting as a **view/query layer** over `m_logs`, arguably
  `LogProcessor`'s job already (it does the actual math) — `UnifiedInfoStorage` is just
  forwarding.
- **Candidate new owner**: keep on whoever owns `m_logs` post-refactor (thin forwarding
  to `LogProcessor` is fine to keep, just move with the log data) — not meaningfully
  separable from cluster 4.

## Cluster 9 — Violation/norm time strings

- **Fields**: none stored — `getViolationTimeString/getOvercoolingTimeString/
  getOverheatingTimeString/getNormTimeString/getUnderHumidTimeString/
  getOverHumidTimeString` all call `m_processor->calculateXxxTime(m_logs,
  m_measureInterval)` then format minutes→"D days, H hours, M minutes" in Russian via
  three private suffix-pluralization helpers (`getDaysSuffix/getHoursSuffix/
  getMinutesSuffix`) duplicated near-identically six times in the .cpp.
- **Readers**: `StorageExportAdapter` only (reports) — no QML consumer found.
- **NOTIFY**: none (same as cluster 8).
- **Semantics**: derived from device data + presentation formatting mixed together.
- **Also in this area**: `m_criticalViolation`/`getIsCriticalViolation()`/
  `criticalViolationFound()` signal/`checkForExceedingViolations()` — **confirmed fully
  dead**: `checkForExceedingViolations` is never called from anywhere (not even
  internally from `setViolationsTable`), so `m_criticalViolation` never becomes true and
  the signal never fires. `getIntervalViolationTime(index,row)`/
  `getIntervalViolationTimeTotal` — also **confirmed dead**, no callers found anywhere
  (the Total variant's body is entirely commented out, always returns 0).
- **Candidate new owner**: move the six duration getters + suffix helpers to
  `LogProcessor` or a dedicated formatter alongside cluster 8; drop
  `checkForExceedingViolations`/`m_criticalViolation`/`criticalViolationFound`/
  `getIntervalViolationTime(Total)` outright — dead code, do not migrate.

## Cluster 10 — Company / location / responsible (report metadata)

- **Fields**: `QString m_companyName` (prop `company`), `m_location` (prop `location`),
  `m_responsible` (prop `responsible`) — all R/W, **none has a NOTIFY signal** in the
  Q_PROPERTY declaration (`Q_PROPERTY(QString location READ getLocation WRITE
  setLocation)` — no third clause) despite the setters being plain no-emit functions
  anyway (`setLocation`/`setResponsible`/`setCompany` never `emit` anything) — consistent
  at least, but means no reactive update if set from C++ while a QML binding is live
  elsewhere (not observed to matter today since only one QML page edits them).
- **Writers**: `ChartsPage.qml` only — three text fields (`onEdited: DeviceInfo.location
  = contents`, etc.) — pure user input, main thread, **not device data at all**.
- **Readers**: `StorageExportAdapter::getCompany/getLocation/getResponsible` (report
  generation — this is literally the only reason these fields exist: to appear on the
  printed PDF/table header).
- **Semantics**: pure app-level/report metadata, zero relation to device parsing —
  cleanest cluster to migrate, no device-thread involvement at all.
- **Candidate new owner**: a small `ReportMetadata`/`ReportSettings`-style QObject
  (could even fold into `Settings` since it's conceptually "what goes on the next
  report," similar in spirit to the daemon report settings) — no dependency on
  `SerialManager` or logs.

## Cluster 11 — Table preset / intervals / violations (si3k range table)

- **Fields**: `int m_currentPresetIndex` (prop `presetIndex`, WRITE aliases to
  `setTableIntervalsDataIndex`), `QVector<TableIntervals::RangeTableEntry>
  m_currentPreset` (`getPreset()`, no Q_PROPERTY), `QVector<TableViolations::
  ViolationCounters> m_currentViolations` (`setViolationsTable`, no direct getter/prop).
- **Writers**: `setTableIntervalsDataIndex(index)` — **note: does not `emit
  presetIndexChanged`** (the emit is commented out: `// emit presetChanged(index);`) —
  called from `TableModelIntervals` (main thread, when user picks a row range in the
  table UI) and is the WRITE target of the `presetIndex` Q_PROPERTY, but since the
  notify never fires, **the `presetIndexChanged`→`TableModelIntervals::
  fillWithPresetValues` connection wired in `ApplicationContext::initConnections()` is
  dead — never actually triggers**. The real preset-selection UI path in
  `MainPage.qml` calls `tableIntervals.fillWithPresetValues(currentIndex)` **directly**
  on the `TableModelIntervals` context property, bypassing `UnifiedInfoStorage`
  entirely — so `presetIndex`/`setTableIntervalsDataIndex` on storage appears to be a
  vestigial, unused round-trip today. `setTableIntervalsData(preset)` — written by
  `TableModelIntervals::setData()`-equivalent sync-back (main thread, after in-UI table
  edits, line `tablemodelintervals.cpp:258`) **and** by
  `Si3kRangeTableHandler::rangeTableReadFinished` → `Qt::QueuedConnection` (worker
  thread → main thread, correctly marshalled). `setViolationsTable(data)` — written by
  `Si3kRangeTableHandler::violationCountersReadFinished`, `Qt::QueuedConnection` (safe).
- **Readers**: `SerialProtocolDispatcher::writeDataToTable()` calls
  `m_si3kTableHandler->writeRangeTable(m_storage->getPreset())` (main thread call
  into worker-thread object, itself wrapped via dispatcher's queued-invoke pattern one
  level up — the storage read here is main-thread-side, fine).
- **NOTIFY**: `presetIndexChanged(int)` (declared, **never actually emitted** — dead),
  `tableIntervalsDataModelChanged(QVector<RangeTableEntry>)` (declared, **no `emit` call
  anywhere in the .cpp at all** — fully dead signal, not even wired), `
  violationsDataChanged(QVector<ViolationCounters>)` (connected: `TableModelViolations::
  fillFromModel`, `Qt::QueuedConnection`).
- **Semantics**: si3k-specific config/table data, genuinely device-adjacent (round-trips
  to/from the device's range table) but orchestrated mostly through
  `TableModelIntervals`/`TableModelViolations` already — `UnifiedInfoStorage`'s role here
  is largely a pass-through/mirror of state those two view-models already own.
- **Candidate new owner**: fold entirely into `TableModelIntervals`/
  `TableModelViolations` (they already hold the canonical data + do the real work);
  `UnifiedInfoStorage`'s copies (`m_currentPreset`, `m_currentPresetIndex`,
  `m_currentViolations`) look redundant/duplicated state that can likely be deleted
  rather than migrated, once `Si3kRangeTableHandler`'s signals are pointed at the table
  models directly instead of via storage.

## Cluster 12 — 102-specific fields (confirmed entirely dead / unused)

- **Fields**: `uint8_t m_volumeLevel` (prop `volumeLevel`), `uint8_t m_rangeValue` (prop
  `rangeValue`), `uint32_t m_blockSizeValue` (prop `blockSizeValue`), `std::array<bool,9>
  m_controlSettings` (`getControlSettings`/`setControlSettings`), `bool m_isControlled`
  (`getControlStatus`/`setControlStatus`).
- **Writers/readers**: grepped exhaustively across `src/` — **`setVolumeLevel`,
  `setRangeValue`, `setBlockSizeValue`, `setControlSettings`, `getControlSettings`,
  `getVolumeLevel`, `getRangeValue`, `getBlockSizeValue` have zero callers anywhere
  outside `unifiedinfostorage.h/.cpp` itself.** `setControlStatus`/`getControlStatus` are
  the one exception: `SerialManager::readControlFlags()` (worker thread) does call
  `setControlStatus(true/false)`, but `getControlStatus()` has **no reader anywhere**
  (write-only, dead in practice).
- **Candidate new owner**: **delete, don't migrate.** These are vestigial fields from an
  earlier design; carrying them into a new ownership model would just relocate dead
  weight. Confirm with the user before deleting outright (out of scope for this
  read-only research pass) but flag prominently for the next phase.

## Cluster 13 — Sensor selection (`isInnerSensor`) — confirmed dead/inert

- **Field**: `bool m_isInnerSensor = true` (prop `isInnerSensor`, READ-only,
  `setSensorType211(bool)` is the only writer).
- **Writers**: `setSensorType211` is declared and defined but **has zero callers**
  anywhere in `src/` (grepped) — the field is permanently stuck at its default `true`.
- **Readers**: `DisplayScreen.qml` reads `DeviceInfo.isInnerSensor` /
  `!DeviceInfo.isInnerSensor` to toggle which of two sensor displays is "active" — since
  the backing field never changes, this UI toggle is effectively frozen at "inner" for
  the life of the app.
- **NOTIFY**: `sensorChanged()` — declared, never emitted (setter never called).
- **Semantics**: looks like an intended 211/212 dual-sensor feature that was never wired
  up to any device-parsing code path.
- **Candidate new owner**: if the dual-sensor toggle is wanted, it needs a real writer
  (likely `SerialManager` for 212 devices, based on a config bit) — otherwise delete
  alongside cluster 12. Flag for product decision, don't silently migrate as "working."

---

## Summary table

| Cluster | Genuinely device data? | Thread-hazard writer | Notes |
|---|---|---|---|
| 1 Identity (sn/fw/model) | Yes | SerialManager (worker) | `modelDevice` doubles as connect-sentinel |
| 2 Device state | Yes (+derived logic in setter) | SerialManager (worker) | prevState field effectively unused standalone |
| 3 Date/time/timezone | Yes, but dual-purpose w/ pending-edit | SerialManager (worker) | dead `setDate`/`setTime` |
| 4 Log data (raw+cut) | Raw=yes; cut/filter=UI state | SerialManager (worker) | property/signal vector mismatch (raw vs cut) |
| 5 Control ranges/flags | Yes, dual-purpose w/ pending-edit | SerialManager (worker) | flags write-only; per-bit accessors dead; 2 fields fully dead |
| 6 Interval/start delay | Yes, dual-purpose w/ pending-edit | SerialManager (worker) | string formatters are pure UI logic |
| 7 Inspection dates | Yes | SerialManager (worker) | QML write+read paths both broken/dead |
| 8 Statistics | Derived from device data | n/a (computed) | always full-log, ignores chart filter |
| 9 Violation/norm strings | Derived from device data | n/a (computed) | criticalViolation/getIntervalViolationTime* dead |
| 10 Company/location/responsible | No — pure app metadata | n/a (QML only) | cleanest migration, no threading concern |
| 11 Preset/intervals/violations | Device-adjacent (si3k) | Si3kRangeTableHandler (worker, but queued) | presetIndex round-trip & tableIntervalsDataModelChanged both dead signals |
| 12 102-specific (volume/range/blockSize/controlSettings) | N/A | n/a | fully dead, delete don't migrate |
| 13 isInnerSensor | N/A (never wired) | n/a | dead, delete or properly implement |

Total: of ~35 Q_PROPERTY/public-surface fields, roughly a third (clusters 12, 13, plus
dead sub-pieces of 5/9/11) are confirmed dead code with zero live callers — worth
deleting outright in the next phase rather than migrating to new ownership.
