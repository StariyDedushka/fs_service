# Task state — UnifiedInfoStorage removal / serial layer rewrite

**Unrelated feature built in this same session, tracked separately**: SD card log
reading for 102/212, `docs/claude/sd-card.md`. Not part of this refactor — noted here
only so it's discoverable from this file.

**Bug fixed**: the chart's time-range slider had no effect for si3k devices (worked fine
for 102/212). Root-caused against a real si3k device via temporary diagnostics: the raw
(pre-decompression) batch — 160 points — all shared the *exact same* timestamp, which
only happens when `ProtocolSi3k::decodeLogOffset()`'s `startSecs + 60*i*measureInterval`
has `measureInterval == 0` (collapses for every `i`). That in turn made
`LogRepository`'s `m_logStartTime == m_logEndTime`, degenerating
`cutLogData()`'s filter (`m_logStartTime + (m_logEndTime - m_logStartTime) * fraction`
collapses to a constant) so every point always passed regardless of slider position.
Checked `getMeasureIntervalEeprom() == 0x3E` for an address conflict with another si3k
field — none found; the device appears to have genuinely had `0` stored there
(unconfigured/reset), not a wrong-address bug.

Fix landed in `SerialManager::readMeasureInterval()` (shared/generic code, not
protocol-specific — `ProtocolSi3k` itself was not touched): the device's raw reported
value is still emitted via `intervalReadFinished()` untouched, so the UI keeps showing
the device's true (possibly misconfigured) state — but the internal `m_measureInterval`
used by `readLogs()`/`parseLogs()` to compute timestamps only adopts a reported value if
it's `> 0`, otherwise keeping the existing safe fallback of `1`. 0 minutes between
measurements isn't physically meaningful under any reading, so this isn't a
reinterpretation of device data, just refusing to propagate an already-invalid value
into timestamp math.

The temporary diagnostics that found this were trimmed after confirming the cause: the
per-slider-drag log in `setLogDataRange()` was removed (too noisy for permanent
logging), and `setLogData()`'s verbose dump was replaced with a single low-noise
`logWarning()` that only fires if `m_logStartTime == m_logEndTime` is ever seen again —
kept permanently since a degenerate span breaks the slider for any data source, not just
this one specific cause. Also fixed, in passing: `setLogData()` previously called
`.first()`/`.last()` on `m_logs` unconditionally after decompression, which is undefined
behavior if `decompressLogs()` ever returns empty from a non-empty input (possible if
the input has exactly one point, since the decompression loop starts at index 1) — now
guarded, logged, and returns early instead. Also noted but not touched: `LogProcessor::
decompressLogs()`'s `measureInterval` parameter is entirely unused inside the function
body — dead parameter, worth cleaning up separately later.

**Status: Implementation complete and verified (build clean, runtime smoke-test clean,
zero QML warnings). `UnifiedInfoStorage` is deleted. A second pass (below, "Round 2")
further trimmed `SerialProtocolDispatcher`'s proxy surface and split `SerialManager`'s
connection/baud-rate logic into its own class, in response to user feedback that both
were re-accumulating bloat. Remaining `refactoring-plan.md` items are optional
follow-on cleanup, not required for correctness.**

## Round 2: dispatcher de-proxying, SerialManager split, export adapter rename
User feedback: "SerialProtocolDispatcher still acts as a proxy... its only goal is to
search for devices and pass selected protocol forward to work with it. SerialManager is
still gigantic... StorageExportAdapter seems excessive when UnifiedInfoStorage is
deleted." Three changes, each verified with a full rebuild + smoke test:

- **`StorageExportAdapter` → `ExportDataAggregator`.** Confirmed it had become pure
  one-line delegation (no transformation left, now that its three sources are already
  shaped like `IExportDataProvider`) — renamed to describe what it actually does
  (compose three sources into one interface) rather than what it used to do (adapt
  `UnifiedInfoStorage`'s mismatched shape). Kept as a class: splitting
  `IExportDataProvider` into three smaller interfaces would mean every exporter
  (`ExportTable102/212/Si3k`, `PdfExporter102/212/Si3k`) takes three constructor params
  instead of one, for zero behavioral gain.
- **`SerialProtocolDispatcher` trimmed from 672 to 313 lines.** Removed entirely: every
  payload-carrying proxy signal that duplicated what `DeviceStatus`/`LogRepository`
  already receive directly from `SerialManager`/`Si3kRangeTableHandler`
  (`controlRangeReadFinished`, `logDataReady`, `inspectionDatesReadFinished`,
  `rangeTableReadFinished`, `rangeTableWriteFinished`, `violationCountersReady`); every
  bare per-field progress signal used only by `MainPage.qml`'s download popup
  (`dateTimeReadFinished`, `serialNumberReadFinished`, `firmwareVersionReadFinished`,
  `timezoneReadFinished`, `startDelayReadFinished`, `intervalReadFinished`,
  `allControlRangesReadFinished` — the popup now listens to `DeviceStatus`'s real
  property-changed signals instead, which already existed); `settingsWriteFinished`
  (moved to `DeviceStatus`, which is what actually triggers the write); and the three
  si3k table-operation triggers (`preloadTableData`/`writeDataToTable`/
  `readViolationCounters`, moved to a new `Si3kTableGateway`, since they were unrelated
  to protocol discovery and only rode along because the dispatcher happened to hold a
  `Si3kRangeTableHandler*`). What's left is exactly what the user described: protocol
  registry, device discovery/connect/retry, and the connection-lifecycle triggers that
  naturally pair with it (`downloadData`, `closeActivePort`) plus the three signals that
  genuinely report on *that* triggered operation's progress (`readingStarted`,
  `readingFinished`, `logsReadFinished`).
- **`Si3kTableGateway`** (new, 73 lines) — the extracted si3k table triggers. No state,
  no signals; `TableModelIntervals`/`TableModelViolations` already receive the resulting
  data directly from `Si3kRangeTableHandler`'s own signals via `ApplicationContext`.
- **`SerialConnectionManager`** (new, 229 lines) — the "find/open/close a physical
  connection + baud-rate juggling" cluster (`autoSearchComPorts`, `identifyDevice`,
  `resetSpeed`, `setHighBaudRate`, `tryRecoverFromSpeedConflict`) extracted out of
  `SerialManager`. Deliberately **not** a `QObject` and has no signals of its own —
  `SerialManager` calls into it synchronously (same thread) and still emits
  `deviceFound`/`disconnected`/`failedToConnect`/`deviceStateRead` itself, so its public
  API and every existing external signal connection (`SerialProtocolDispatcher`,
  `DeviceStatus`) needed zero changes. Read/write operations (11 read + 6 write methods)
  and polling stayed on `SerialManager` — judged to be inherent domain bulk (one device
  has many parameters, each needs its own protocol command + parse), not tangled
  concerns, and polling's timer directly triggers `SerialManager`'s own read methods on
  each tick, so splitting it out would've meant passing callbacks back across the split
  for no real separation-of-concerns benefit.

## What actually shipped (Round 1 — differs from the original plan in two ways, see below)
- `SerialTransport` (new) — owns `QSerialPort`, raw I/O only.
- `SerialManager` — unchanged responsibilities, now emits payload-carrying signals
  instead of writing into a shared storage object.
- `SerialProtocolDispatcher` — kept, narrowed to protocol selection + connect/search/
  retry orchestration + forwarding operation-trigger calls (downloadData, si3k table
  read/write). No longer caches any device-parameter values.
- `DeviceStatus` (new) — device identity/state/parameters read-model + edit-staging
  buffer (sn, fwVersion, modelDevice, deviceState, dateTime, timezoneShift,
  measureInterval, startDelay, control ranges, measurements). Split out of
  `SerialProtocolDispatcher` **after** an initial pass had folded it in there directly —
  that shape started accumulating exactly the read/write-method sprawl this refactor
  exists to eliminate (flagged explicitly during review), so it was pulled back out into
  its own single-purpose class. This is the one deviation from the original "fold status
  into the dispatcher" call made mid-refactor; original plan's separate `DeviceStatus`
  class (from `serial-architecture-after.md`'s first draft) turned out to be correct
  after all.
- `LogRepository` (new) — log data, chart time-range filter, stats, violation-time
  strings, inspection dates.
- `ReportMetadata` (new) — company/location/responsible. Exists only because `Settings`
  (which already had orphaned properties for this) lives in `core`, and `services/reports`
  cannot depend on `core` without a circular dependency.
- `StorageExportAdapter` — rewritten to delegate to `DeviceStatus` + `LogRepository` +
  `ReportMetadata` instead of `UnifiedInfoStorage`.
- `TableModelIntervals` / `TableModelViolations` — storage dependency removed; each was
  already the canonical owner of its own data.
- QML fully migrated off `DeviceInfo` (deleted singleton): `DevicePage.qml`,
  `MainPage.qml`, `ChartsPage.qml`, `DisplayScreen.qml`, `WizardStepSummary.qml` now
  bind to `SerialDispatcher` (lifecycle), `DeviceStatus` (device parameters),
  `LogRepository` (logs), `ReportMetadata` (report fields).
- `DevicePage.qml:394`'s direct unmarshalled `SerialDispatcher.manager.writeAllSettings()`
  call is gone — replaced with `DeviceStatus.applyDeviceSettings()`, which stages the
  edited dateTime/ranges/interval/delay by value on the main thread and hands them to
  the worker thread via `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`.
- `unifiedinfostorage.h/.cpp` deleted, removed from `services/storage/CMakeLists.txt`.

## Decisions from the user, and how each was actually resolved
1. **Delete unused code** — done piecemeal during the rewrite (e.g. the always-false
   `getIsCriticalViolation` hardcoded rather than carried forward as dead state).
   `refactoring-plan.md`'s cluster 12/13 dead-code items not yet swept as a dedicated
   pass — still open, low priority.
2. **Fix the inspection date** — root cause confirmed: `UnifiedInfoStorage::
   setInspectionDateFromString` was an empty stub (body entirely commented out) and the
   device protocol has no "set inspection date to X" command at all
   (`buildWriteInspectionCommand` encodes no date payload — write-only, timestamps at
   the device's own current time). Fixed by removing the fake editable `DateInput` and
   replacing it with: a read-only `LogRepository.lastInspectionDate` display (new
   property, sourced from the real `inspectionDatesReadFinished` data) + a
   "Отметить поверку" button wired to a new, real `DeviceStatus.writeInspectionDate()`
   invokable.
3. **`isInnerSensor` left as-is** — was always `true`, never toggled anywhere in the
   old code. Kept as a local `readonly property bool isInnerSensor: true` in
   `DisplayScreen.qml` rather than reintroduced as a C++ property with no writer.
4. **Rewire runtime reconnecting (multi-device sessions)** — `DeviceStatus::
   resetDeviceStatus()` clears every cached field on `disconnected`/`failedToConnect`,
   so a second, different device connecting later in the same session can't observe
   stale data from whichever device was connected before.
5. **`Si3kTableManager` (`Si3kRangeTableHandler`) — tighter/more structurally sound** —
   not yet done. Its QML singleton registration was removed (confirmed zero QML usages),
   but the internal EEPROM-constant-duplication cleanup from `refactoring-plan.md` is
   still open.

## Verification performed
- `cmake --build .` — clean, zero errors, after every major step and again after the
  final `UnifiedInfoStorage` deletion.
- Runtime smoke test (`QT_QPA_PLATFORM=offscreen`, few-second run): app launches, COM
  port initializes, table models construct, WebEngine chart page loads, zero
  `ReferenceError`s, zero `Connections... no signal of the target matches the name`
  warnings.
- No hardware available in this environment — device I/O itself was never exercised
  here. Verification is build+log-based only; say so plainly, don't imply hardware
  testing happened.

## Round 3: real mid-session disconnect detection, status panel layout
User report: charts/device tabs stayed enabled after the device disconnected. Root
cause confirmed by code review: `MainPage.qml`'s `connected`/`dataReceived` reset logic
on `SerialDispatcher::disconnected` was already correct, and the button-click
disconnect path (`SerialDispatcher.closeActivePort()`) already round-trips to it
correctly — but a **physical** disconnect (device unplugged mid-session) never fired
`disconnected()` at all, since nothing consumed `SerialTransport::errorOccurred`
beyond logging it. This was exactly the "not yet done" item below. Fixed in
`SerialManager`'s constructor: on `QSerialPort::ResourceError` (what Qt reports when the
underlying device physically disappears) while the port is open, it now calls
`stopPollTimer()`, closes the transport directly (skipping `closeSerialPort()`'s
`resetSpeed()`, which would otherwise try to negotiate a baud rate with a port that no
longer has a device on the other end and block for its timeout), and emits
`disconnected()` — reusing the exact same signal path the button-click disconnect
already used, so no other file needed to change.

Also: `MainPage.qml`'s status panel restyled so "Устройство" matches "Состояние"'s
existing label-above-value layout (small gray label, bordered value box beneath) —
previously "Устройство" used `DisplayField`'s horizontal label-left layout while
"Состояние" used a vertical one; now both are the same symmetric pair shape.

## Not yet done (optional follow-on, no correctness impact)
- `refactoring-plan.md` dead-code sweep (decision #1, remaining part).
- `Si3kRangeTableHandler` internal cleanup (decision #5, remaining part).
- `buildCommand`/`calculateChecksum` consolidation across the three protocol classes
  (flagged safe/optional in `data-integrity.md`).
- The final structured architectural report requested in the original spec (§30/§31) —
  content for it is captured above and across the other `docs/claude/*.md` files, but
  hasn't been assembled into one final document yet.

## Constraints reaffirmed for whoever continues this
- No hardware in this environment — verification is build+log-based only.
- `data-integrity.md` is the standing contract — check every protocol-file change
  against it before committing to it. No protocol/command/checksum/parsing code was
  touched anywhere in this refactor.
- Watch for the specific god-object trap this task fell into twice (`DeviceStatus`
  folded into `SerialProtocolDispatcher`, then `SerialProtocolDispatcher` itself
  re-accumulating proxy signals + unrelated operation forwarding): any single class that
  both caches "current device" values AND owns orchestration/lifecycle logic AND
  forwards operation triggers for unrelated subsystems is a sign to split, not extend.
  `DeviceStatus` vs `SerialProtocolDispatcher` vs `Si3kTableGateway` is the reference
  split for device-parameter-state vs connection-lifecycle vs unrelated-subsystem
  triggers. `SerialConnectionManager`'s plain-class-with-no-signals pattern (called
  synchronously by the QObject that still owns the actual signal emissions) is the
  reference for splitting a worker-thread class without rippling its external API.

## New, separately-tracked task: 102/212 PDF report generation

**Status: implementation complete, build clean, offscreen smoke test clean (zero QML/JS
errors). Not verified against real hardware/SD data — see "What couldn't be tested"
below.** Full detail in `docs/claude/reports.md` and `docs/claude/chart-export.md`;
this entry is a pointer + summary, not a duplicate.

Goal: reproduce the report 212 devices already self-generate on SD insertion, from
either a live device session or an SD-only session, reusing the existing `ExportManager`
/`AbstractPdfExporter`/`IExportDataProvider` architecture — no parallel report system. A
sample PDF (`TH212_Graphics_000022.pdf`) was the sole source of truth for structure.

Key changes: `ApplicationContext` now wires `ExportManager::setActiveTable/setActivePdf`
and `DeviceStatus::setModelFromSdRead()` off `SDManager::logDataReady` too (previously
SD-only sessions couldn't generate a PDF at all — `m_activePdf` stayed null).
`ReportMetadata` gained `nextCalibrationDate`/`isExternalSensor` (manual fields, no
existing computation for either exists). `LogProcessor`/`LogRepository`/
`IExportDataProvider`'s stat getters gained a `bool external = false` parameter
(default preserves every existing call site including `PdfExporterSi3k`, verified by
grep). New `AbstractPdfExporter::drawStandardReport()` is the shared 102/212 report
body — both `createPdf()` overrides are now one-line calls to it. New
`ChartExportBridge` + hidden `ChartExportView.qml` (a second `WebEngineView` loading
the same `temp_chart.js`, not a second chart engine) produce the two fixed-range chart
images on demand, replacing the old passive/racy `chart.png` disk side-channel — Si3k's
own chart.png pipeline is untouched. `ChartsPage.qml`'s interactive chart gained four
per-variable toggle checkboxes (internal/external × temperature/humidity), previously
decoded-but-discarded data now reachable.

**What couldn't be tested without real data/hardware:** the actual `ChartExportBridge`
capture round-trip (`requestChart` → JS render → `html2canvas` → `deliverImage` →
`imageReady`) was verified to *initialize* correctly (both WebChannel objects connect,
confirmed via offscreen log output — "Chart export mode active" alongside the
interactive view's own "dataBridge obtained successfully"), but a full `generatePdf()`
call with real log data was not exercised — no live device or SD card available in this
environment. Generated PDF visual structure was not compared against the sample beyond
code-level layout matching (no real dataset to render). The interactive chart's new
toggle checkboxes were verified not to throw at startup (a real null-guard bug was
caught and fixed this way — checkbox `checked: true` fires `checkedChanged` during its
own construction, before later siblings/the `dataBridgeWrapper` id exist yet) but not
exercised against live chart data.

### Round 2: real-hardware feedback, several fixes

User generated a real report from an SD-read 212 device. Findings and fixes:

- **`ChartExportView.qml` covered the whole app in a white rectangle.** Root cause:
  it was a separate top-level `Window` positioned off-screen via `x`/`y` — several
  Linux window managers ignore a new window's requested position and place it
  themselves (often at/near the origin), showing it as an opaque rectangle on top of
  everything. Fixed by making it a plain `Item` living inside `Main.qml`'s own
  `Window` instead, positioned off-screen in the parent's *local* coordinate space —
  guaranteed to never be composited to screen regardless of WM behavior, since it's
  not a second OS-level window at all.
- **XLSX crash on the second report generation** (`ASSERT failure in checkDimensions:
  "row should start from 1 instead of 0"`). Pre-existing bug in `ExportTable102`/
  `ExportTable212` (not introduced this task, but only reachable once SD-only sessions
  could generate reports at all — see the SD-wiring fix above), unrelated to `Si3k`
  (which already reset correctly). Full detail in `reports.md`.
- **Report layout, revised after seeing a real render:** landscape orientation (was
  portrait), header cut down to just Местоположение/Организация/Ответственное лицо
  evenly spread (device-info block + signature + Датчик checkbox removed — the
  checkbox row's internal/external labels had been overlapping, made moot by removing
  it), title made to word-wrap/measure instead of using a fixed box a long date range
  could overflow, charts placed side by side instead of stacked, and the entire
  statistics section removed for 102/212 (explicitly requested — Si3k keeps its own,
  unaffected). See `reports.md` for the current exact layout.
- **Range slider label showed 1970-epoch time until the user first dragged it.**
  `ChartsPage.qml`'s live label binding called `LogRepository.getLogsStartTime()`
  (a Q_INVOKABLE method, not a tracked property) inside its expression — QML's
  binding engine only re-evaluates on tracked property reads, and the reset-to-[0,1]
  handler was a no-op the first time (already 0/1 by default), so nothing ever forced
  a re-evaluation once real log data arrived. Fixed with an explicit `logsRevision`
  counter bumped on `LogRepository::logsTimePeriodChanged` and read (unused) inside
  the formatting function, giving the binding a tracked dependency on "new logs
  arrived".

Status: all four fixes verified via clean rebuild + offscreen smoke test (zero QML/JS
errors). Real-hardware re-verification of the report's visual output after the layout
changes was not repeated in this environment — still no hardware/SD access here.

### Round 3: restored device info, actually rendered a test PDF this time

User: the sample PDF has the device's full name/SN/sensor/next-calibration fields (the
Round 2 simplification had gone too far removing them); charts should be stacked one
above the other again (not side by side) but vertically compressed so both still fit.

- Restored the Изделие/Датчик checkbox/Серийный №/Следующая поверка + Подпись block,
  positioned below the 3-field header row. Fixed the checkbox spacing bug properly
  this time (computed from actual rendered width, not a fixed offset).
- Charts back to stacked, each scaled to fit half the remaining page height.
- **Built a temporary `tools/pdftest/` CMake target** (a fake `IExportDataProvider` +
  synthetic chart images, linked straight against the `reports` library) specifically
  to render an actual PDF and read it back with the PDF-reading tool, instead of
  trusting code review alone a third time. This caught a real bug immediately: the
  chart images were captured at `ChartExportView.qml`'s old 900×500 aspect, so
  compressing them to fit a short stacked-layout height left them narrow with huge
  empty gray gutters on either side. Fixed by changing `ChartExportView.qml`'s
  capture size to 1600×340 (wide/short, matching the layout that actually uses it)
  and making the chart's card background hug the scaled image's width instead of
  always spanning the full page. Re-rendered and confirmed the fix visually. The test
  target and its CMakeLists.txt entry were removed after use — `git status` confirmed
  no trace left in the tree.

**Lesson for next time:** given `IExportDataProvider` is a small, easily-fakeable
interface and `AbstractPdfExporter::drawStandardReport()` doesn't depend on Qt GUI
event loop state, this kind of throwaway render-and-read-back harness is cheap and
should be the default way to verify PDF/report layout changes in this environment,
rather than reasoning about `QPainter` coordinate math by eye.

## New, separately-tracked task: cross-platform UI hardening (Windows 10/11 + Linux, HiDPI)

**Status: the diagnosed, evidence-backed fixes are implemented and verified on Linux
(clean rebuild + offscreen smoke test after every stage). Nothing here is
Windows-verified — no Windows machine is available in this environment. See
"What still needs a human with Windows access" below before considering this closed.**
Full detail in `docs/claude/ui-cross-platform.md` and `docs/claude/chartjs-windows.md`;
this entry is a pointer + summary.

User asked for a full cross-platform UI audit and rewrite, citing two concrete bugs:
the interactive Chart.js chart doesn't render on Windows 11 (but still works for PDF
export), and checkboxes pixelate at Windows DPI scale > 100%. Per the user's own
explicit process (audit before changes, no big-bang rewrite, verify after each stage),
the work was scoped to: diagnose and fix the two concrete bugs precisely, consolidate
the theme/font inconsistencies a full audit actually found, and explicitly **not**
rewrite all ~40 QML pages wholesale — that scope-narrowing was proposed via
`EnterPlanMode`/`ExitPlanMode` and the user approved it.

**What was done:**
- **Chart.js Windows fix**: `ChartsPage.qml`'s `WebEngineView` was eagerly constructed
  as a `StackLayout` child while hidden (not the initial tab) — a known
  QtWebEngine/RHI-backend compositor-attach failure class, asymmetric between
  Windows' D3D11 RHI default and Linux's OpenGL default. Fixed by deferring
  construction behind a `Loader` gated on "tab shown at least once"
  (`isActiveTab`/`chartSurfaceReady` properties), matching why the always-visible
  `ChartExportView` never had this problem. Also dropped an unnecessary anonymous
  off-the-record `WebEngineProfile` in favor of the shared default one `ChartExportView`
  already used. Full diagnosis chain in `chartjs-windows.md`.
- **Checkbox HiDPI fix**: the app's only checkbox component (`LabeledCheckbox.qml`)
  wrapped a completely unstyled native `CheckBox` (no `QQuickStyle` was ever set, so
  style resolution was platform-dependent) with an item-level `scale: 1.5` transform
  stacked on top of the style's raster checkmark glyph. New `AppCheckBox.qml`: a
  `CheckBox` with a fully vector/`Canvas`-drawn `indicator:`, real pixel sizing (no
  `scale` hack). `LabeledCheckbox`'s public API unchanged, so its 10 call sites
  needed zero changes; three call sites that explicitly set the now-removed
  `checkboxScale: 1.5` (`DaemonReportSettingsForm.qml`) were updated.
- **Explicit `QQuickStyle::setStyle("Basic")`** in `main.cpp` — the app never set a
  style before, so it silently inherited whatever the platform default happened to
  resolve to. Required adding `QuickControls2` to the root `find_package(Qt6 ...)`
  and linking `Qt6::QuickControls2` into both the `core` library and the `fs_service`
  executable target directly (the executable compiles `main.cpp` a second time itself
  — an existing project quirk, not something this pass introduced).
- **Font consolidation**: all `font.pointSize` uses (9, across `DisplayField.qml`,
  `LcdSign1.qml`/`LcdSign2.qml`, `DevicePage.qml`, `DisplayScreen.qml`, `MainPage.qml`)
  converted to `font.pixelSize`, since mixing the two means some text scales with the
  OS's separate text-scaling setting and some doesn't. Dead `Technology.ttf` font
  resource (bundled, never referenced anywhere) removed.
- **Theme consolidation**: 32 hardcoded hex-color literals across 12 files replaced
  with `AppTheme.*` references — either reusing an existing token where the literal
  already closely matched one, or adding a new precisely-named token preserving the
  exact prior value where it didn't (safer than guessing a "close enough" existing
  token with no way to visually verify the result here). 12 hardcoded colors across 5
  deliberately-excluded files (`SevenSegmentDisplay.qml`, `LcdLabel.qml`,
  `LcdSign1.qml`/`LcdSign2.qml`, `DisplayScreen.qml`) were left untouched — bespoke
  device-LCD-mimic styling, not part of the general design system, not implicated in
  either diagnosed bug. Also removed a dead commented-out code block in
  `CustomTabButton.qml` found while auditing its one live color literal.

**Explicitly descoped, flagged rather than silently decided:** a full visual rewrite
of all ~40 QML pages. The user's own request (§43–44) mandated staged, verified work
and forbade a big-bang rewrite; combined with having no Windows machine to verify
speculative visual changes against, expanding scope to every page risked regressing
working UI for unverifiable gains. If the user wants that pass too, it should be
scoped as its own separate follow-up, not silently folded into this one.

**What still needs a human with Windows access** (cannot be exercised in this
environment at all):
- Confirm the Chart.js fix actually resolves the Windows 11 symptom.
- The full requested test matrix: Windows 10 and Windows 11, each at 100/125/150/175/
  200% scaling; window resize/maximize/restore; moving the window between monitors
  with different DPI; `AppCheckBox` at each scale factor (checked/unchecked/hovered/
  pressed/disabled/focused).
- Windows packaging/deployment (`windeployqt` + WebEngine's additional deployment
  files) — no packaging scripts exist in this repo at all, so this is unstarted, not
  just untested.
- A real on-screen (non-offscreen) regression check on Linux of the `ChartsPage` tab
  switch after the `Loader` change — the offscreen smoke test confirmed the
  WebEngineView is no longer constructed until the tab is shown, but a real visible
  run exercising the actual tab click was not performed (avoided popping up a GUI
  window unprompted mid-session; ask if you want this run).

## New, separately-tracked task: deployment scripts (Windows installer, Linux .rpm)

**Status: written, documented, lightly validated (`.desktop` file validated clean,
both shell scripts pass `bash -n`), but not run end-to-end** — `rpmbuild` isn't
installed in this environment (only its RPM metadata) and there's no Windows/
PowerShell available at all, so neither script has actually produced a package here.
Full detail and known limitations in `deploy/linux/README.md` and
`deploy/windows/README.md`.

- **Linux**: `deploy/linux/build_rpm.sh` + `fs-service.spec` produce a self-contained
  `.rpm` bundling the project's own Qt 6.11 runtime under `/opt/fs_service`, with a
  `/usr/bin/fs_service` wrapper pointing Qt at it. Bundling (rather than depending on
  `qt6-*` system packages, the more usual "clean" native-packaging approach) was a
  deliberate, documented call: Fedora currently ships Qt 6.10.x while this project
  requires 6.11 exactly. Explicitly avoided AppImage per request. Shared libraries
  are computed via `ldd` against the actual built binary (not hand-listed); plugins/
  QML modules are a curated list matching the project's declared Qt components — if
  a future change adds a new Qt module/QML import, that list needs a matching entry
  or the packaged build will fail at runtime with a "plugin/module not found" error
  that a normal dev build (against a full Qt install) won't reproduce.
- **Windows**: `deploy/windows/build_installer.ps1` + `fs_service.iss` build Release,
  run `windeployqt`, and compile an Inno Setup installer. Installs per-user under
  `%LocalAppData%` (no admin rights) rather than Program Files — deliberate, not just
  a default: it sidesteps `Settings`/`main.cpp`'s pre-existing reliance on a writable
  app directory for `config.ini` and `logs\` (see both READMEs' "known app-level
  limitations" — not fixed here, since that's an app-code change, out of scope for a
  packaging task, just documented so it isn't lost).
- **Real fix landed, not just documented**: root `CMakeLists.txt` unconditionally
  passed `-fuse-ld=mold`/`-pipe` — GCC/Clang-only flags that would have broken an
  MSVC build outright, before packaging ever entered the picture. Gated both behind
  `if(NOT MSVC)` (MinGW-w64 on Windows still gets them; only MSVC skips them).
  Verified this doesn't regress the existing Linux build (clean rebuild + offscreen
  smoke test, unchanged since the flags still apply there).

**What still needs a human to actually run:** the RPM build end-to-end on a Fedora
machine with `rpm-build` installed (confirm the curated plugin/qml list is actually
sufficient — this is the single most likely thing to be incomplete, since it was
reasoned from the project's declared Qt components rather than verified against a
real launch); the Windows installer end-to-end on real Windows with Qt 6.11 + Inno
Setup installed; and, per the deploy READMEs, adding real app icons
(`resources/app-icon.png` / `.ico`) before either is used for a real release.

### Round 2: root-caused the Windows "fails silently" report — two real build bugs found

User reported `build_installer.ps1` "fails silently" on a Windows machine with Qt
6.10.2 (not 6.11, which the project required at the time, and which the user can't
obtain). Rather than guess, verified empirically: extracted Qt 6.10.3 `-devel`/
runtime RPMs (`dnf download`, no `sudo`/system install — the initially-installed Qt6
on this Fedora machine only had `-devel` packages for `qtbase`, not the others) into
an isolated prefix, patched an isolated *copy* of the repo to require 6.10, and did
a full build against it.

- **Finding 1 — the Qt 6.11 requirement was unnecessary.** The isolated build
  compiled and linked 100% of the codebase (every `.cpp`, every `.qml`) against Qt
  6.10.3 with zero errors on the first attempt (module resolution, not just source
  compatibility). Root `CMakeLists.txt` now requires 6.10, not 6.11 — this alone
  unblocks the user, whose machine only has 6.10.2.
- **Finding 2 — a real, independent, from-scratch-build-breaking bug**, found while
  chasing why the *first* isolated-build attempt still failed to link even after
  fixing the version: `src/utils/CMakeLists.txt` linked a hand-declared `IMPORTED`
  static library pointing at a hardcoded path,
  `include/spdlog/build/libspdlog.a` — which nothing in this project's own build
  process ever produces. It only "worked" on machines (like this one) where someone
  had, at some point outside of git history, manually pre-built spdlog at that
  exact location. The root `CMakeLists.txt` separately, correctly, fetches and
  builds spdlog fresh via `FetchContent_MakeAvailable(spdlog)` — but
  `src/utils/CMakeLists.txt` never referenced that target, so on any fresh checkout
  (this includes the user's Windows machine, any CI, or any other dev's first
  clone) the compile succeeds all the way through and the *final* link step fails
  with "no rule to make target .../libspdlog.a". This is almost certainly the
  actual root cause of the reported Windows failure, independent of the Qt version
  question — fixed by linking `spdlog::spdlog` (the real FetchContent target)
  instead. Verified by rebuilding both the isolated Qt-6.10.3 copy and the real
  project (against the real Qt 6.11.0 here) clean end to end after the fix.
- **The "silent" part** was `build_installer.ps1` never actually being silent — a
  double-clicked `.ps1`'s console window closes immediately on exit regardless of
  success/failure, so any error flashed and vanished. Rewrote the script with
  try/catch printing the real error explicitly, numbered progress output, and a
  "Press Enter to close" pause before exiting either way (`-NoPause` to skip for
  CI); the README now also says to run it from an already-open terminal.
- Also fixed in passing, discovered while investigating the version requirement:
  root `CMakeLists.txt` unconditionally passed `-fuse-ld=mold`/`-pipe` (GCC/Clang-
  only flags) — this was already gated behind `if(NOT MSVC)` in the previous
  deployment-scripts round, no new change here, just reconfirmed still correct.
- Updated both deploy READMEs' Qt-version framing: the Linux `.rpm`'s "must bundle
  Qt because Fedora only has 6.10" rationale no longer holds now that the project
  itself only needs 6.10 — bundling is kept as a deliberate portability choice, not
  a forced one, and the README now says how to switch to depending on system
  `qt6-*` packages instead if a smaller package is preferred (not done automatically
  — that's a real behavior change deserving its own decision, not a side effect of
  this fix).

**Still unverified**: the actual Windows build end-to-end (no Windows machine
available here either) — what changed this round is that two real, previously-
undiagnosed bugs were found and fixed with empirical evidence (an actual successful
isolated build), not just reasoned about from reading the CMake files.

### Round 3: a third real bug (QXlsx), found while answering "can I just copy the source to Windows"

While verifying that answer, tried actually removing the hardcoded-path workaround
for QXlsx too (same class of bug as spdlog, `src/services/reports/CMakeLists.txt`
linked `${QXLSX_LIB_DIR}/libQXlsx.a` from a **hardcoded absolute path containing this
machine's own home directory** — even more broken than spdlog's, since no other
machine could ever have that exact path, and it's a Linux ELF `.a` regardless). Fixed
the same way: link `QXlsx::QXlsx`, the target the root `CMakeLists.txt`'s
`FetchContent_MakeAvailable(QXlsx)` is supposed to provide.

That surfaced a **third**, independent, previously-undiagnosed bug:
`FetchContent_Declare(QXlsx GIT_REPOSITORY ...)` never actually worked — the QXlsx
GitHub repo has no `CMakeLists.txt` at its root; the real buildable project is
nested in a `QXlsx/` subdirectory. Without `SOURCE_SUBDIR QXlsx`, FetchContent
cloned the repo fine but then silently found no `CMakeLists.txt` to process at the
root — no error, `QXlsx::QXlsx` just never got defined. This was almost certainly
the reason the hardcoded-manually-prebuilt-library workaround existed in the first
place: the "correct" FetchContent-based path was never functional to begin with.

Also found and fixed in the same pass: even after fixing both the spdlog and QXlsx
target references to use the FetchContent-provided targets, `target_link_libraries`
still failed to resolve `QXlsx::QXlsx` with a "target was not found" error, despite
`spdlog::spdlog` resolving fine with the *same* forward-reference pattern (both
consumed by an `add_subdirectory()` that runs before the corresponding
`FetchContent_MakeAvailable()` call). Rather than rely on that forward-reference
working for either (confirmed unreliable, not something to build on), moved both
`FetchContent_Declare`/`FetchContent_MakeAvailable` calls to run *before* all the
`add_subdirectory()` calls that consume their targets — removes the ordering
ambiguity for both, not just QXlsx.

**Verified with a fully clean build**: deleted `CMakeCache.txt`/`CMakeFiles`/`_deps`
entirely and reconfigured + rebuilt from scratch (not an incremental
`cmake --build .`, which could have masked stale `_deps` state) — clean configure,
clean full build, clean offscreen smoke test. This is the strongest verification
this project's CMake setup has had this session: no hardcoded paths, no manually
pre-built dependencies required, no reliance on files that happen to already exist
outside git history.

**Answer to "can I just copy the project directory to Windows and expect it to
build"**: now, yes, source-tree-only (exclude `build/`, and `include/` is no longer
needed by the build itself post-fix, though harmless to leave). Before this round's
three fixes, the honest answer would have been no — regardless of the Qt 6.10/6.11
question, the QXlsx hardcoded path alone would have failed the link step on any
machine other than this exact one, Windows very much included.

## Regression: `QQuickStyle::setStyle("Basic")` caused black/invisible controls

User report (single message): the ChartsPage internal/external `TabBar`, the
data-download `Popup` on `MainPage`, and the `CustomComboBox` selector on `DevicePage`
all rendered with large black areas; separately, the `Label`s showing "%", "°C", and
":" on `DisplayScreen` (the LCD-mimic panel) rendered in white/invisible text.

**Root cause**: `"Basic"` (set earlier this session, see the cross-platform UI
hardening entry above) assumes the app themes every native control explicitly. It
doesn't — `TabBar`, `Popup` (on `MainPage`), and plain `Label` elements were all left
at style defaults. `"Fusion"`, which is what this app rendered with by default before
`QQuickStyle::setStyle(...)` was ever called, already applies sensible light-theme
colors to those unstyled controls; `Basic`'s defaults assume a fully-themed app and
render black/blank where that theming is missing.

**Fix**: reverted `QQuickStyle::setStyle("Basic")` → `QQuickStyle::setStyle("Fusion")`
in `src/core/main.cpp` (comment updated with the reasoning). This is a real fix, not a
revert-and-hope: Fusion is bundled with every desktop Qt6 install (same
"one consistent cross-platform style" goal Basic was chosen for) and doesn't carry
Basic's "you must theme everything yourself" assumption that this app doesn't (yet)
meet everywhere.

**Defense-in-depth, per explicit user instruction**: rather than rely solely on the
style default going forward, audited every `Label` in `src/ui/qml/*.qml` for a missing
explicit `color:` (22 `Label` declarations total, via an awk brace-depth scan). Found
4 lacking one and added `color: AppTheme.textPrimary` to each:
`DevicePage.qml` ("Дата и время" heading) and `DisplayScreen.qml` (the `celsiusSign`
"°C", `humidityDisplayPercent` "%", and `colonSeparator` ":" labels — these three are
exactly what the user described as "white"). `AppTheme` is a `pragma Singleton` in the
same `fs_service.UI` QML module as both files, so no new `import` was needed (matches
existing unqualified `AppTheme.*` usage already present elsewhere in both files).

**`CustomComboBox.qml`**: already explicitly themed (`background`, `contentItem`,
`delegate`, and its `popup`'s `background` all set via `AppTheme` tokens) — the one
part still left at the `QQuickStyle` default was the dropdown-arrow `indicator`, which
pulls in a style-bundled asset. Added an explicit vector-drawn `indicator:` (a small
`Canvas`-painted triangle, same pattern as `AppCheckBox.qml`'s checkmark) so the
control no longer depends on any style default at all, not just the parts that were
visibly broken.

**`MainPage.qml`'s `loadingPopup`**: confirmed it has no explicit `background:`
anywhere in its declaration — it was relying entirely on the `Popup` style default,
consistent with the "huge black rectangle on the edges" report and with the Fusion
revert being the actual fix (no separate code change made here; Fusion's own `Popup`
background is themed reasonably, unlike Basic's).

**Verified**: full rebuild (`cmake --build .` in the `Desktop_Qt_6_11_0-...` build
dir) succeeded with no errors; `QT_QPA_PLATFORM=offscreen` smoke run produced no new
QML warnings/errors.

**Not verified — real limitation of this environment**: no on-screen display is
available here, only the offscreen smoke test above, which catches QML
warnings/errors but cannot detect color or rendering regressions. The Fusion-style
revert and the `CustomComboBox` indicator fix are both well-reasoned (Fusion is
confirmed to be this app's actual prior working default; the removed indicator
dependency is confirmed to be the only unstyled part of that component) but not
visually confirmed against a running GUI. Please check on a real display and report
back if anything still looks wrong.

## Bug: `build_installer.ps1` failed to parse on a real Windows run (em dashes)

User ran the script for real (`build_installer.ps1 -QtDir ...`) on a Russian-locale
Windows machine and got PowerShell parser errors — "Непредвиденная лексема" (unexpected
token) at several `throw`/`Write-Warning` string literals, plus unmatched braces
cascading from the first bad token.

**Root cause**: the script's error/warning strings used a real em dash character (—,
U+2014) for readability. The file is UTF-8 **without a BOM**. Windows PowerShell 5.1
(`powershell.exe`, the built-in one — not PowerShell 7's `pwsh.exe`) does not assume
UTF-8 for a BOM-less script file; it falls back to the system's legacy ANSI codepage,
which on this user's machine is Windows-1251 (Cyrillic). Read under that codepage, the
em dash's 3-byte UTF-8 encoding (`E2 80 94`) decodes as three separate Cyrillic-ish
characters (`вЂ”`), which land **inside a double-quoted string literal** and desync the
tokenizer — hence "unexpected token", followed by cascading "missing closing brace"
errors as the parser lost track of the rest of the file. This is a known, common
PowerShell footgun on non-English Windows installs, not specific to this script or
this user's setup.

**Fix**: replaced all 8 em dashes in `build_installer.ps1` with a plain ASCII hyphen
(`-`), removing the dependency on file-encoding detection entirely, rather than adding
a UTF-8 BOM (which would fix it too, but is fragile — a BOM can silently get stripped
by editors/git-diff tooling on a future edit, reintroducing the exact same bug).
`fs_service.iss`'s 3 em dashes were left as-is: they're only inside `;`-comment lines,
which Inno Setup's preprocessor treats as opaque to end-of-line regardless of content,
so they can't break parsing the way a quoted-string em dash can — no functional risk,
low priority to touch.

**Verified**: `grep -P '[^\x00-\x7F]'` now returns nothing for `build_installer.ps1`
(confirmed pure ASCII). Could not re-run the actual script here (no PowerShell
available in this Linux environment, `pwsh` isn't installed) — the fix is verified by
removing the confirmed-bad byte sequence, not by re-executing the script. Please
re-run on the Windows machine and report back.

## New: fs_service_daemon integrated as a CMake subproject; daemon audited (not fixed)

User request: build `fs_service_daemon` (a separate sibling-directory project — a
small headless "applet" that polls COM ports for a 102/212/si3k device and launches
`fs_service.exe` with `--execpath`/device/port args once one is found) together with
`fs_service` from one CMake build, add a matching Windows installer script, and audit
the daemon's own code for bugs **without changing it** (supervision required first).

### Build integration

Root `CMakeLists.txt`: added an `add_subdirectory(${FS_SERVICE_DAEMON_DIR}
${CMAKE_CURRENT_BINARY_DIR}/fs_service_daemon)` block, guarded by
`if(EXISTS "${FS_SERVICE_DAEMON_DIR}/CMakeLists.txt")` — `../fs_service_daemon`
relative to this repo. An explicit `BINARY_DIR` is required because the source
directory sits outside this project's own source tree (CMake can't otherwise map it
onto a path inside this project's binary tree). Missing sibling checkout →
`message(WARNING ...)` and fs_service alone still configures — not a hard
requirement, so a fs_service-only clone/CI without the daemon repo isn't broken.
Placed *before* the `if(NOT MSVC)` block that appends `-pipe` to `CMAKE_CXX_FLAGS`
(a directory-scoped variable that would otherwise leak into the daemon's own
compile flags) — deliberate ordering, not incidental.

**Verified**: full clean `cmake --build .` produces both `fs_service` and
`appfs_service_daemon` from one pass, no target-name collisions, no new warnings —
lands at `<build>/fs_service_daemon/appfs_service_daemon`. Nothing in
`fs_service_daemon`'s own `CMakeLists.txt` or source was touched.

### `deploy/windows/build_installer.ps1` updated for the combined build

After the existing `fs_service.exe` build/locate step, added a second, non-fatal
`Get-ChildItem -Recurse -Filter "appfs_service_daemon.exe"` lookup (same pattern
already used for `fs_service.exe`) — if found, it's copied into the same
`deploy-stage` directory and run through its own separate `windeployqt` pass (the
daemon links a much smaller Qt module set — Core/SerialPort/Gui only, no
Quick/WebEngine/Multimedia — so its own dependency walk can surface files the
fs_service pass alone wouldn't stage; windeployqt only adds what's missing, doesn't
disturb the existing staged files). Missing daemon build → `Write-Warning`, not
`throw` — mirrors the CMake-side graceful skip. **No `fs_service.iss` change was
needed**: `[Files]` already wildcards the whole staged directory, so the daemon exe
and its DLLs get picked up automatically.

**Deliberately not done**: no Start Menu shortcut, autostart/registry `Run` entry, or
scheduled task for the daemon — it's staged but nothing launches it after install.
Not assumed since how/when it should run (login autostart? manual? a service?)
wasn't specified — flagged in `deploy/windows/README.md` for whoever wires that up.

**Verified**: script re-read end to end for brace/try-catch balance and re-checked
for non-ASCII bytes (none) after edits; the CMake integration itself was verified
via the Linux build above. **Not verified**: the actual Windows run of this updated
script — same standing limitation as the rest of this deploy tooling, no Windows
machine available here.

### Daemon code audit — real bugs found, **not fixed at the time**, awaiting supervision

**Update: user reviewed and approved all 8 findings below ("Each point is correct,
should be fixed") — all are now fixed. See "Daemon fixes applied" further down for
what actually changed.**

Per the user's explicit instruction. Ranked most to least severe:

1. **Critical — serial communication is completely non-functional as committed.**
   `SerialManager::splitCommands()` (`fs_service_daemon/src/serial/serialmanager.cpp`)
   hardcodes `commandSize = 9` with a comment describing a 9-byte wire format
   (`F0 00 00 EA E5 CMD D1 D2 CS`). But none of the three protocol classes actually
   build a 9-byte command matching that layout: `Protocol102::buildCommand` and
   `Protocol212::buildCommand` both `resize(7)` and write exactly 7 bytes
   (`F0 EA E5 CMD D1 D2 CS`) — this **is** the correct, real format: the main
   `fs_service` app's own `SerialTransport::splitCommands` uses `commandSize = 7`
   with a comment matching that exact 7-byte layout, and its own
   `ProtocolSi3k::buildCommand` also correctly does `resize(7)`. Consequences in the
   daemon:
   - **102 and 212**: `splitCommands` sees `remaining (7) < commandSize (9)` on the
     very first iteration and returns an **empty list**, so `requestData()`'s loop
     body never executes — nothing is ever written to the serial port, and it
     silently returns an empty response every time. Device handshake/identification
     for these two protocols cannot succeed.
   - **si3k**: has a second, compounding bug — the daemon's
     `ProtocolSi3k::buildCommand` (unlike the real app's) does `cmd.resize(9)` but
     still only assigns bytes 0–6, same as the other two. Bytes 7–8 are **never
     initialized** — `QByteArray::resize()` does not zero new bytes — so every si3k
     command sent by this daemon has two bytes of uninitialized garbage memory
     appended to it on the wire.
   - Net effect: as committed, this daemon cannot detect a 102, 212, or si3k device
     over serial at all. This looks like a mid-refactor/copy-paste regression
     against the working main-app implementation, not a deliberate design choice.

2. **`SerialProtocolDispatcher`'s device-found wiring bypasses its own bookkeeping
   slot.** The constructor does
   `connect(manager, &SerialManager::deviceFound, this, &SerialProtocolDispatcher::deviceFound)`
   — a signal-to-signal forwarding connection — rather than connecting to the
   private `onDeviceFound(...)` slot that already exists specifically to reset
   `m_isSearching = false`. That slot is dead code, never invoked. Currently
   harmless in practice (the poll timer is stopped by `main.cpp` immediately after
   the first `deviceFound`, so `m_isSearching` never needs to be checked again), but
   is a real bug in the search-state bookkeeping that would surface the moment any
   retry/reconnect path is added.

3. **`main.cpp`: `parser.positionalArguments().first()` on a possibly-empty list.**
   The daemon declares `--execpath` as both a named option *and* a positional
   argument, but only ever reads `positionalArguments()`. If the daemon is invoked
   with `--execpath <path>` (which the option's own existence and help text imply is
   supported), `<path>` is consumed as that option's value, not as a positional
   argument — `positionalArguments()` comes back empty and `.first()` on an empty
   `QStringList` is undefined behavior (crash risk in a release build).

4. **The daemon's own silent-launch handoff is broken.**
   `ApplicationInterface::openApplication()` does `args << "--daemon "` (note the
   trailing space) when `noGuiMode` is true, then launches `fs_service.exe` with
   that as its first argument via `QProcess::startDetached`. But `fs_service`'s own
   `main.cpp` has **no `--daemon`/`--nogui` option registered at all** — that whole
   block is commented out (`// QCommandLineOption noGuiOption("nogui", ...)`).
   `QCommandLineParser::process()` exits the process with an error on an
   unrecognized `--`-prefixed argument by default — so today, running the daemon
   with `--nogui` would make it launch fs_service with an argument that causes
   fs_service to immediately fail to start, instead of starting silently.

5. **`class ApplicationInterface : QObject`** (`applicationinterface.h`) — missing
   `public`, so this is *private* inheritance from a `Q_OBJECT` base. Compiles today
   only because nothing currently upcasts an `ApplicationInterface*` to `QObject*`
   from outside the class; would break the moment anyone tries to `connect()`
   to/from it or `qobject_cast<QObject*>` it from outside.

6. **Dead, unwired files.** `src/serial/CMakeLists.txt` declares a `serial` static
   library and links `storage`/`utils` — targets that don't exist anywhere in this
   project — but nothing `add_subdirectory()`s it; the root `CMakeLists.txt` lists
   the same `.cpp`/`.h` files directly in `qt_add_executable()` instead. Reads like
   a leftover copy of fs_service's own `src/services/serial/CMakeLists.txt`
   template. Its neighbor `si3ktablehandler.cpp/.h` similarly isn't `#include`d or
   compiled by anything — dead source, currently harmless.

7. **Minor: stale comment.** `serialprotocoldispatcher.h` says "Менеджер создаётся и
   владеется в ApplicationContext" (manager is created/owned by ApplicationContext)
   — there is no `ApplicationContext` class in this daemon at all; copy-pasted from
   the main app's own dispatcher header.

8. **Worth a decision, not clearly a bug**: after successfully finding a device and
   launching fs_service, `main.cpp` never calls `QCoreApplication::quit()`/`exit()`
   — the daemon keeps running an idle event loop (poll timer already stopped)
   indefinitely instead of exiting. May be intentional if something external is
   meant to keep restarting/supervising it, but doesn't match the "one-shot: find a
   device, hand off, done" shape the rest of the code implies.

None of the above were changed — reported here for the user to decide on/supervise a
fix, per their explicit instruction.

### Daemon fixes applied (user approved all 8 findings above)

Also noticed and fixed one more thing while verifying fix 3 by actually running the
daemon: `QCommandLineOption executablePath(QStringList() << "execpath", "...")` was
missing its third constructor argument (`valueName`) — without it, a
`QCommandLineOption` defaults to a boolean flag, so `--execpath <path>` could never
actually carry a value at all (`parser.value(executablePath)` would always come back
empty, and `<path>` would be left as an unconsumed positional argument instead).
This wasn't in the original 8-point list — it only surfaced when fix 3's own
`parser.isSet(executablePath)` branch was actually exercised end to end. Fixed by
adding `"path"` as the third constructor argument.

1. **Serial commandSize/buildCommand mismatch (critical).**
   `SerialManager::splitCommands()`: `commandSize` 9 → 7, comment corrected to
   `F0 EA E5 CMD D1 D2 CS`. `ProtocolSi3k::buildCommand()`: `cmd.resize(9)` →
   `cmd.resize(7)`. This unifies si3k onto the same 7-byte format 102/212 already
   used (and that the real fs_service app's own si3k implementation uses) — no
   protocol-specific behavior was changed beyond removing the two bugs.
2. **`SerialProtocolDispatcher` device-found wiring.** Constructor now connects
   `SerialManager::deviceFound` to the `onDeviceFound` slot (which resets
   `m_isSearching` and re-emits) instead of forwarding straight to the dispatcher's
   own `deviceFound` signal.
3. **`main.cpp`: `positionalArguments().first()` on a possibly-empty list.** Now
   checks `parser.isSet(executablePath)` first (reading `parser.value(...)`), falls
   back to `positionalArguments()` only if non-empty, otherwise leaves `execPath`
   empty and hits the existing "specify --execpath" error path instead of crashing.
   Required the `valueName` fix above to actually work end to end.
4. **Broken `--daemon ` handoff flag.** Removed entirely from
   `ApplicationInterface::openApplication()` — fs_service has no such option to
   receive (confirmed: that block is commented out in its own `main.cpp`) and
   already infers silent-launch mode on its own from being started with device+port
   positional args, gated by its own persisted `Settings::daemonLaunchGui()`.
   `noGuiMode` stays as a parameter (`Q_UNUSED`) in case a real opt-in flag is added
   to fs_service later.
5. **`ApplicationInterface : QObject`** → `class ApplicationInterface : public QObject`.
6. **Dead, unwired files removed**: `src/serial/CMakeLists.txt` (declared a `serial`
   library linking `storage`/`utils` targets that don't exist in this project;
   nothing `add_subdirectory()`'d it) and `si3ktablehandler.cpp`/`.h` (confirmed,
   while deleting, that these were more than just unreferenced — they `#include
   "data_structures.h"`, a header that doesn't exist anywhere in this project, and
   call `ProtocolSi3k::buildReadEepromCommand(...)`, a method that doesn't exist on
   this daemon's `ProtocolSi3k` — this file could never have compiled if it had been
   added to the build; pure copy-paste leftover from the main app, not a
   near-functional feature that was one wire-up away from working).
7. **Stale ownership comment** in `serialprotocoldispatcher.h` — corrected from
   "created and owned by ApplicationContext" (a class that doesn't exist in this
   daemon) to describe what the code actually does: created in `main()`, ownership
   passed to the dispatcher, which deletes it in its own destructor.
8. **Daemon never exited after handoff.** Added `QCoreApplication::quit();` right
   after `interface.openApplication(...)`/`dispatcher.stopPollTimer()` in `main.cpp`
   — safe because `QProcess::startDetached` fully detaches the launched fs_service
   process, so it keeps running after the daemon exits.

**Verified**: full clean `cmake --build .` (both `fs_service` and
`appfs_service_daemon`) succeeds with no errors or new warnings. Ran the daemon
directly (offscreen-safe, no GUI/serial hardware needed for these checks):
`--help` prints correctly; no args prints the expected "specify --execpath" message
and exits `-1` (no crash — confirms fix 3); `--execpath /tmp/fake_fs_service` and the
old bare-positional-argument form both now correctly parse the path and proceed to
"Initialized COM port" / "Protocol set" before being killed by a timeout (confirms
both fix 3 and the `valueName` fix). Also ran `fs_service` itself offscreen — no new
QML warnings after the daemon/CMakeLists.txt changes. **Not verified**: actual serial
communication against real 102/212/si3k hardware (no device attached in this
environment) — the commandSize/buildCommand fix (finding 1) is a static/logical
correction verified by re-deriving the byte layout against the real fs_service app's
own (working) implementation, not by testing against a physical device.

None of these fixes touched `fs_service`'s own source — only
`fs_service_daemon/src/**` files, per the audit's original scope. All changes are
plain unstaged working-tree edits in the `fs_service_daemon` repo (nothing staged or
committed) — that repo already had its own unrelated uncommitted work in progress
(a `device`/`port`-parameter threading change through `deviceFound` signals) when
this audit began; these fixes were applied on top of that existing working tree
without disturbing it.

## Version bump: fs_service 0.1 → 1.0

Changed the one authoritative source (`project(fs_service VERSION 1.0 ...)` in the
root `CMakeLists.txt`) — both `deploy/windows/build_installer.ps1` (regex-reads it
from `CMakeLists.txt`) and `deploy/linux/build_rpm.sh` (same) already derive the
packaged version from this at build time, so neither needed a separate edit. Also
bumped the two manual-invocation fallback defaults that exist purely for running the
packaging tools without their wrapper scripts: `deploy/windows/fs_service.iss`'s
`#ifndef MyAppVersion #define MyAppVersion "1.0"` and
`deploy/linux/fs-service.spec`'s `Version: %{?app_version}%{!?app_version:1.0}`.
Left the `.spec` file's changelog stub (`* Thu Jan 01 1970 fs_corp - 0.1-1`)
untouched — it's a dated historical record placeholder, not a current-version field;
changing it wouldn't reflect anything true and the date is itself already a
placeholder needing a real entry at actual release time.

`fs_service_daemon` was not versioned as part of this change — its own
`CMakeLists.txt` (`project(fs_service_daemon VERSION 0.1 ...)`) is a separate
project (see below for its Linux packaging update, separate from this section).

## fs_service_daemon bundled into the Linux .rpm too (Windows was already done)

User: "I need the installers to install both programs as a bundle for each
platform." The Windows side (`build_installer.ps1`/`fs_service.iss`) already did
this from the earlier CMake-integration round. The Linux `.rpm` did not yet — the
daemon was building (via the CMake `add_subdirectory`) but `build_rpm.sh`/
`fs-service.spec` had no idea it existed, so it was never packaged.

**The real obstacle for Linux, that Windows doesn't have**: `build_rpm.sh` builds
from a `git archive HEAD` **tarball**, not the live working tree (deliberate, for
build reproducibility — see the existing "uncommitted changes" warning it already
had for fs_service itself). That tarball only contains `fs_service`'s own repo
content — `fs_service_daemon` is a separate git repo entirely outside it, so even
though the root `CMakeLists.txt`'s `add_subdirectory(../fs_service_daemon ...)`
would look for a sibling directory, rpmbuild's isolated `BUILD/` sandbox would never
have one there. Fixed by having `build_rpm.sh` build a **second** tarball
specifically for `fs_service_daemon` (same `git archive HEAD` pattern, same
uncommitted-changes warning, now applied to that repo too) with `fs_service_daemon/`
as its own top-level directory, and having `fs-service.spec`'s `%prep` extract it
into `..` (i.e. `%_builddir`, a sibling of the extracted `fs-service-<version>/`
tree) — reproduces the exact sibling-directory layout the CMake integration expects,
just inside rpmbuild's sandbox instead of the real filesystem.

**Made fully optional, matching the CMake/Windows-side pattern**: `build_rpm.sh`
checks for `../fs_service_daemon/CMakeLists.txt` the same way the root
`CMakeLists.txt` does, and passes `--define "with_daemon 0|1"` to `rpmbuild`
accordingly. `fs-service.spec` gates every daemon-related bit — the `Source4`/
`Source5` declarations, the `%prep` extraction, the `%install` binary/wrapper/ldd
block, the `%files` entry — behind `%if 0%{?with_daemon}` / `%endif`. Missing
sibling checkout → RPM with fs_service alone, no error, matching how the CMake
configure and the Windows script both already degrade gracefully.

**New file**: `deploy/linux/fs-service-daemon-wrapper.sh`, installed as
`/usr/bin/fs_service_daemon` — same pattern as the existing `fs-service-wrapper.sh`
(points `LD_LIBRARY_PATH`/`QT_PLUGIN_PATH` at the bundled `/opt/fs_service` tree,
then execs the real binary). Simpler than the fs_service wrapper: no
`QML2_IMPORT_PATH`/WebEngine env vars, since the daemon links only Core/SerialPort/
Gui, and no `cd`-to-a-writable-data-dir step, since the daemon doesn't read/write
any files relative to its CWD (unlike fs_service's `config.ini`/`logs/`).

**`fs-service.spec`'s `%install`**: installs `appfs_service_daemon` under
`/opt/fs_service/bin/` (already covered by the existing blanket `/opt/fs_service/`
line in `%files`, no new entry needed there) and the wrapper at
`%{_bindir}/fs_service_daemon` (new `%files` entry, gated). Re-runs `ldd` against
the daemon binary independently and merges into the *same* `/opt/fs_service/lib/`
directory fs_service's own pass already populated — its dependency set
(Core/SerialPort/Gui) is a strict subset of fs_service's own, so this is expected to
copy nothing new, but re-derives that rather than assuming it, same "not
hand-guessed" reasoning the existing ldd pass already documents. `cp -Ln` (no
clobber) means any library already staged is silently skipped, not duplicated or
erroring.

**Verified**: `bash -n` on both the updated `build_rpm.sh` and the new wrapper
script (syntax only — this machine has no `rpmbuild`/`rpmspec` installed, so the
`.spec` file's `%if`/`%endif` structure was verified by careful manual re-read, not
a tool). Actually dry-ran the new `git archive --prefix="fs_service_daemon/" ...`
tarball logic standalone (not the full script) and confirmed via `tar -tzf` that it
produces exactly the sibling-directory layout `%prep`'s `tar -xzf %{SOURCE4} -C ..`
needs. **Not verified**: an actual end-to-end `rpmbuild` run — no `rpmbuild` on this
machine (matches the same standing limitation already noted elsewhere in this repo's
Linux packaging work). Please run `deploy/linux/build_rpm.sh` for real and report
back.

**Same caveat as before, now doubled**: `fs_service_daemon` currently has
uncommitted local changes (the 8 bug fixes from the prior round, plus the
`--execpath` `valueName` fix) — `build_rpm.sh` packages from `git archive HEAD` for
*both* repos, so **neither fs_service's nor the daemon's uncommitted changes will be
in the built RPM** until both are committed. The script prints a `WARNING` for each
repo independently when it detects this, but won't block the build.

## Real hardware bug fixed: TMFC 102 device corrupted by every command (missing wake burst)

User report: "212 and si3k work properly. 102 has a fatal flaw — something in our
code is breaking the device completely. It sends the handshake without the first
byte. It seems like every other request also receives a null first byte." Asked to
cross-reference `/home/leonidas/programming/qt_projects/FSTool` — a separate,
unrelated project the user confirmed is a guaranteed-working reference
implementation for the same TMFC 102/212/si3k serial protocol.

**Root cause, found by reading FSTool's `src/serialportmanager.cpp`
`SerialPortManager::writeData()`**: before writing *any* command frame that starts
with `F0 EA E5`, FSTool unconditionally writes a separate 3-byte "wake" burst
(`F0 00 00`), waits for it to flush (`waitForBytesWritten(30)`), then a 2ms settle
delay — only then does it write the real 7-byte command frame
(`F0 EA E5 CMD D1 D2 CS`). This is applied identically to every protocol (102/212/
si3k) and every command type (reads and writes), in FSTool's shared transport layer,
not per-protocol code.

**Confirmed absent in both of our implementations**: `fs_service`'s own
`SerialTransport::requestData()`/`sendCommands()`
(`src/services/serial/serialtransport.cpp`) and `fs_service_daemon`'s
`SerialManager::requestData()`/`sendCommands()` both wrote the raw command frame
directly (`m_serialPort->write(commandList[i])`) with no preceding wake burst at
all — in either codebase, for any protocol. Also compared `protocol102.cpp` between
our two repos and FSTool's equivalent handshake/command-byte logic: identical 7-byte
frame layout (`F0 EA E5 CMD D1 D2 CS`) everywhere — the missing piece was never in
protocol-specific code, only in the shared transport/write path.

**Why only 102 fails and not 212/si3k, despite the missing wake burst being
protocol-agnostic**: FSTool applies the wake burst unconditionally to all three
protocols' frames alike — there's no protocol-specific gating in FSTool either. The
most consistent read of the evidence is a hardware/firmware sensitivity difference
between this specific 102 unit and the 212/si3k units already tested, not a
code-level difference in how our three protocols are handled (there isn't one, in
either repo) — some devices tolerate a "cold" UART start better than others, and
this one apparently doesn't.

**This also explains a comment I misdiagnosed two rounds ago**: the daemon's
original (pre-fix) `SerialManager::splitCommands()` had `commandSize = 9` with a
comment describing `F0 00 00 EA E5 CMD D1 D2 CS` — at the time I treated this as
simply a wrong/stale comment and fixed the *size* mismatch bug it was causing
(`commandSize` 9 → 7). In hindsight this was very likely someone's own earlier,
incomplete attempt at the same wake-byte concept found here — just merged into one
malformed 9-byte frame instead of FSTool's two separate writes with a settle delay
in between. That size-mismatch fix was still correct for the bug it targeted; this
round is the actual missing wake-burst mechanism itself.

**Fix applied identically in both repos** — new private `writeFrame()` helper,
replacing the direct `m_serialPort->write(commandList[i])` call in both
`requestData()` and `sendCommands()`:
- `fs_service/src/services/serial/serialtransport.h` / `.cpp`:
  `SerialTransport::writeFrame(const QByteArray &frame)`.
- `fs_service_daemon/src/serial/serialmanager.h` / `.cpp`:
  `SerialManager::writeFrame(const QByteArray &frame)`.

Both: if `frame` is ≥3 bytes and starts with `F0 EA E5`, write `F0 00 00` first,
`waitForBytesWritten(30)`, `QThread::msleep(2)`, then write and return the result of
writing the real frame — matching FSTool's sequence exactly, applied unconditionally
(not gated to 102 specifically, matching FSTool's own lack of protocol-specific
gating, and consistent with the "hardware sensitivity, not protocol-specific code"
diagnosis above).

**Verified**: full clean `cmake --build .` — both `fs_service` and
`appfs_service_daemon` compile with no errors. `QT_QPA_PLATFORM=offscreen` smoke run
of `fs_service` shows no new QML warnings. **Not verified against real hardware** —
no 102/212/si3k device attached in this environment; the fix is a direct, exact port
of FSTool's own confirmed-working sequence, not a novel guess, but only the user can
confirm it actually resolves the corruption on the real 102 unit. Please test and
report back — if the 102 unit still shows the same symptom, the next thing to check
would be whether this specific unit needs a *longer* settle delay than FSTool's 2ms,
or a wake burst before the very first (`0x15` handshake) command specifically issued
right after `open()`/baud-rate changes, where the port may be "colder" than for a
mid-session command.

## Round 2: wake-burst fix wasn't enough — two more real bugs found (one fixed, one applied on request)

After the wake-burst fix, user report: "It now doesn't respond to the handshake. It
worked exactly once and broke after that. Also it returned local log time as year
2080, which isn't written to its memory." Two separate, real bugs — both pre-existing
(not introduced by the wake-burst fix; almost certainly just never reachable before
since 102's handshake was broken until that fix, so a full `readLogs()` cycle for 102
had likely never actually completed until now).

### Fixed: `Protocol102::parseLogs()` — timestamp drift, not re-syncing to service points

`src/services/serial/protocol102.cpp`. The 102 archive format embeds periodic
"service point" records (flags `0x2`/`0x3`) throughout the log stream that
re-establish the actual device timestamp — this is directly analogous to a
resync/checkpoint marker. The old code read the base timestamp **once**, from a
fixed bit offset (21) near the very start of the block, then just added 60 seconds
per subsequent data record all the way to the end of the archive, never re-reading
any of the embedded service-point records after the first. On a long enough archive
(this device apparently has a lot of logged history), that single-running-`+60s`
assumption drifts further from ground truth with every record with nothing to correct
it — confirmed against FSTool's `SerialPortManager::getBlock()`, which re-reads
`lastKnownTime` from *every* service-point record it encounters, not just the first.
A wildly wrong date like 2080 the user confirmed isn't actually on the device is
exactly the kind of result unbounded drift produces, not device-side corruption.

Rewrote `parseLogs()`'s per-record loop to match FSTool's algorithm exactly: on a
service-point record (`flag2`/`flag3`), re-extract `daysAfter2015`/`minutes` from
*that* record's own byte offset (`selectBits(..., i)`, not a fixed offset-0 read) and
reset `lastKnownTime` from it; on a data record (`flag1`), use the current
`lastKnownTime` as that point's timestamp, then advance it by 60s for the next point,
same as before — the difference is only that a later service-point record now
overrides the running total instead of being ignored. Also switched the first data
point after a checkpoint to use the checkpoint's own raw time directly (matching
FSTool) rather than the old code's `+60s`-from-checkpoint convention for the very
first point — a one-interval semantic difference, not the drift bug itself, but
adopted for consistency with the reference implementation since there was no
independent evidence the old convention was intentional.

**Verified**: clean rebuild (`protocol102.cpp` recompiles with zero warnings),
`fs_service`'s `libserial.a` relinks, full offscreen smoke test clean. **Not verified
against real hardware or a real archive** — no device or captured log dump available
in this environment; correctness is by direct structural correspondence to FSTool's
confirmed-working algorithm, not by re-running the actual parse against real bytes.

### Applied on request: log-read timeout raised 10s → 60s (likely explains "stops responding")

Root cause theory, not proven against hardware but structurally well-supported:
`SerialManager::readLogs()` reads the whole archive under a **fixed 10-second hard
deadline** (`requestData(cmd, 100, 10000)`). `SerialTransport::requestData()`'s inner
read loop keeps accepting new bytes as they arrive, but is still bounded by an
absolute `QDeadlineTimer(globalTimeoutMs)` — once 10s of wall-clock time passes, it
stops, *even if data is still actively streaming in*. FSTool's equivalent
(`readFlashAddr`) has no such fixed cap at all: it resets its retry countdown every
time new bytes arrive and only gives up after a sustained *stall* (~170 consecutive
40ms slices with zero progress, not a fixed total time). If this 102 unit's archive
(plausibly large, given "a lot of logged history" per the timestamp-drift bug above)
takes longer than 10s to fully arrive even at 115200 baud, our code would cut the
transfer off mid-stream — corrupting the tail of what `parseLogs()` then has to work
with (compounding the date bug further) *and* leaving the device mid-transmission
when the very next command (the baud-rate reset) goes out right after, which is a
very plausible way for a device to end up ignoring/not-responding-to everything that
follows. Consistent with 212 "working": 212's archive may simply be small enough to
always finish inside the old 10s window. si3k never exercises this at all — its
`buildSetBaudRateCommand`/`buildResetBaudRateCommand` are both stubbed to return
empty in this codebase, so si3k's `readLogs()` never switches to 115200 or hits this
timeout in the first place; it isn't a valid comparison point either way.

**Deliberately not applied**: restructuring `SerialTransport::requestData()` itself
into a fully progress-based (no fixed cap) wait, matching FSTool exactly — that
method is shared by every command this app sends, including many small ones where an
unbounded progress-based wait risks hanging far too long against a genuinely dead or
disconnected port. Flagged as the more thorough fix if 60s still isn't enough, but a
much bigger-blast-radius change than raising one call site's timeout, so left for a
deliberate follow-up rather than bundled in here.

**Change**: `SerialManager::readLogs()`'s `requestData(m_protocol->buildReadLogsCommand(), 100, 10000)`
→ `..., 100, 60000)` — the log-read call only; no other `requestData()` call site
touched. **Verified**: clean rebuild, no warnings. **Not verified against real
hardware** — same standing limitation as the rest of this round; only the user can
confirm whether 60s is actually enough for this device's archive, or whether the
progress-based rewrite ends up being necessary after all.

## Round 3: real hardware log obtained — both round-2 diagnoses were corrected

User re-tested and reported: log read now completes fully, but the resulting date is
"completely wrong - 2024" (previously 2080), and the device still stops responding
after a safe disconnect. Then shared the actual pasted console output from a real
102-device session, and separately it turned out the app's own spdlog file
(`~/.fs_service/logs/logs.txt`) exists directly on this dev machine — the session was
run here, not on a separate Windows box, with a real 102 logger attached. Reading
that file directly (it has timestamps the pasted console log didn't) resolved both
open questions with actual evidence instead of further guessing.

### `parseLogs()`: the round-2 "fix" was itself wrong — reverted

The pasted log showed 3933 parsed points collapsing into a reported date range of
just 44 minutes (`15.11.2024 12:22:00` to `13:06:00`) — impossible for a 1-point-a-
minute archive. Root cause: `Protocol212::parseLogs()` — confirmed still working —
uses the exact single-fixed-header-read algorithm the *original* `Protocol102::parseLogs()`
had, before round 2 changed it. The round-2 change modeled 102's `flags==2/3` records
on FSTool's `getBlock()`, which re-syncs a timestamp from every such record — but
that's the wrong model here: `Protocol102::parseControlRange()` independently reads
the *same* bit range from a `flags==2/3` record as a control-range bitmask ("R"),
not a timestamp. The archive's real format is one combined 48-bit header record at
offset 0 (4 bits flags + 1 bit cntrl + 16-bit R + 16-bit DaysAfter2015 + 11-bit
Minutes = 48 bits exactly, one 6-byte record) — not a repeating checkpoint. Reverted
`parseLogs()` to the single-header-read algorithm, matching `Protocol212`'s proven
version exactly (skip `flags==2/3` records rather than re-decoding them, single
`+60s` running increment from the one header read at bit offset 21). Also added a
diagnostic log line (`Protocol102::parseLogs header: DaysAfter2015=... Minutes=...
first16B=...`) so the next real test's log file shows the actual decoded header
values directly, rather than needing to infer them from the final chart/date-range
output — the "2024" question (still off, by how much and why, is unresolved) needs
that data point before guessing further.

### `buildResetBaudRateCommand()`: found and fixed with actual reproducible evidence

Grepping the real spdlog file for every past log-read across this device's history
(spanning 2026-08-20 and 2026-08-22, three separate sessions) showed the baud-rate
*reset* (back to 9600, sent via command byte `0x3C`) failing **every single time** —
either "no response" or "rejected" — while the *switch to* 115200 (command 230, same
command `buildSetBaudRateCommand` uses) succeeded every time in the same sessions
("Baud rate changed on PC to 115200" / "Device confirmed working at 115200 baud
rate"). This is the first hardware-communication finding in this whole
investigation backed by actual reproducible log evidence rather than static-code
comparison alone. Root cause: `Protocol102::buildResetBaudRateCommand()` sent a
different, apparently-unsupported command (`0x3C`) instead of reusing command 230
with 9600 encoded in the data bytes — which is exactly what FSTool's reference
implementation does (no separate reset command exists there at all). Since our
`resetSpeed()` unconditionally forces the *PC-side* port back to 9600 regardless of
whether the device acknowledged, a device that never accepted the reset would be
left listening at 115200 while the PC assumes 9600 — a real mismatch that fully
explains "stops responding" after any session that read logs (which always switches
to 115200 first).

**Fix applied**: `Protocol102::buildResetBaudRateCommand()` now calls
`buildSetBaudRateCommand(9600)` (reusing the already-proven-working 230 command);
`parseResetBaudRateResponse()` now delegates to `parseBaudRateResponse()` (same ack
byte, 230, since it's the same command now). `Protocol212`/`ProtocolSi3k` were
**not** touched — they share the identical `0x3C`-based code, but the user has
reported no issue with 212, and there's no equivalent log evidence for either of
them failing, so left alone rather than changed on inference alone.

**Verified**: clean rebuild, `protocol102.cpp` recompiles with zero warnings,
`libserial.a`/`fs_service` relink, offscreen smoke test clean. **Not yet verified
against real hardware** — this is applied but not yet re-tested on the actual 102
device. Please re-run a full connect → read logs → disconnect cycle and check: (1)
whether the device responds normally on the next connection attempt, and (2) the new
`Protocol102::parseLogs header: ...` log line's `DaysAfter2015`/`Minutes` values, so
the remaining date question can be resolved from actual decoded data instead of
further inference.

## Round 4: the "2080" date turned out to not be a bug at all

User's own explanation, after seeing the round-3 findings: the device's log points
were recorded while its *internal clock* had been set to an incorrect time by the
user themselves; `parseLogs()` correctly returns whatever time was stored in each
point, and that's confirmed correct against the chart display. Not a code bug —
`Protocol102::parseLogs()` stays as reverted in round 3 (single fixed-header read,
matching `Protocol212`'s proven-working algorithm). The diagnostic log line added in
round 3 (`Protocol102::parseLogs header: DaysAfter2015=... Minutes=... first16B=...`)
was left in place — harmless, and useful if a similar question comes up again.

## Round 4: two Windows/UI fixes + three new status popups

### Fixed: black border around the download popup, Windows-only

`MainPage.qml`'s `loadingPopup` (the "Читаем дату и время устройства..." progress
card) had no explicit `background:` on the `Popup` itself — the visible card look
came entirely from a child `Rectangle`, but the `Popup`'s own background was left at
whatever Qt Quick Controls' active style (Fusion) draws by default. Same root cause
class as the earlier TabBar/ComboBox black-rectangle regressions this session: two
platforms aren't guaranteed to render an unstyled control default identically. Fixed
with `background: Item {}`, matching the "no control should rely on an unthemed
style default for anything visibly onscreen" rule established earlier this session.

### Added: three status popups + a reusable `StatusPopup.qml` component

New file `src/ui/qml/StatusPopup.qml` — a small transient success/failure card
(vector-drawn checkmark or X on a `Canvas`, same technique as `AppCheckBox.qml`'s
checkmark; colors from `AppTheme.success`/`successSoft`/`danger`/`dangerSoft`),
auto-dismissing after 2.5s via a `show(message)` function. Registered in
`src/ui/CMakeLists.txt`'s `QML_FILES`.

Three instances wired into `MainPage.qml`:
- `downloadSuccessPopup` (success) — on `SerialDispatcher.onLogsReadFinished`.
- `connectFailedPopup` (failure) — on `SerialDispatcher.onFailedToConnect` (in
  `btnConnect`'s existing Connections block, alongside the button-state reset and
  sound that were already there).
- `downloadFailedPopup` (failure) — on a **new** `logsReadFailed()` signal.

**New signal added**: `SerialManager::logsReadFailed()` (declared in
`serialmanager.h`, forwarded through `SerialProtocolDispatcher::logsReadFailed()`
the same way `logsReadFinished` already is). `SerialManager::readLogs()`'s
empty-response early-return branch now emits this instead of `logsReadFinished()`.
This is also a real, independent bug fix found while wiring the new popup: before
this change, a *failed* log download emitted the exact same signal as a successful
one, so `loadingPopup`'s completion step ("Чтение завершено!" text + success sound)
would incorrectly fire even when the read had failed. `loadingPopup` now closes
(without the success flourish) on `logsReadFailed` too.

### Fixed + redesigned: si3k violation-counters button

User report: "the violations table for the device doesn't show up, including the
download button it's supposed to have." Root cause, found by reading
`readViolationsBtn`'s binding: `enabled: tableRight.enabled && tableRight.rows !== 0`
— the button that's supposed to populate the table required the table to
**already have rows** before it would enable itself. Since nothing else ever
populates that table, the button could never turn on through normal use. Removed
that condition entirely; it now just tracks whether the table is visible and hasn't
been checked yet this session (`enabled: tableRight.isVisible &&
!tableRight.violationsChecked`).

Redesigned per the user's request:
- Size 80×30 (was `tableRight.width / 2` × 40), positioned `anchors.centerIn:
  tableRight` (was anchored below the table) — appears centered over the table
  once it's visible (`tableRight.isVisible`, driven by `root.dataReceived`, which
  the existing top-level `Connections` block already only sets `true` on
  `SerialDispatcher.onLogsReadFinished` — i.e. already exactly "after the logs are
  read", no change needed there).
- On click, sets a new `tableRight.violationsChecked` property and calls the
  existing `Si3kTableGateway.readViolationCounters()`.
- If violations are found (`tableRight.rows > 0` after the read), the button just
  disappears and the table renders the rows normally (already worked once the
  enable-bug was fixed — no rendering-side bug found).
- If none are found, the button is replaced by a `Text` in the same spot reading
  "Данные нарушений не обнаружены" in `AppTheme.textDisabled` (the "slightly grey,
  looks inactive" token), and a new `noViolationsPopup` (`StatusPopup`, styled as
  success — finding no violations is a good outcome, not a failure) shows the same
  message transiently.
- Detecting "the check just completed, and found nothing" needed `tableViolations`'s
  `modelReset()` signal specifically, not a `tableRight.rows` change handler —
  `rows` won't fire a change signal for a table that was already empty and stays
  empty (0 → 0 isn't a change), which is exactly the case that needs to be detected
  here. `modelReset()` (inherited from `QAbstractItemModel`, already emitted by the
  existing `TableModelViolations::fillFromModel()` via `beginResetModel()`/
  `endResetModel()`) fires unconditionally on every check, whether or not the row
  count changed.
- `tableRight.violationsChecked` resets to `false` in the existing top-level
  `Connections { target: SerialDispatcher }` block's `onDeviceFound`/`onDisconnected`
  handlers, alongside where `dataReceived`/`connected` already reset — otherwise a
  second connect/download cycle later in the same app run would find the button
  permanently used up from the first one.

**Verified**: clean rebuild, no warnings; offscreen smoke test clean (no QML
binding/parse errors, including the forward-references to `tableRight`/`tableViolations`
from earlier-declared blocks, which QML resolves at binding-evaluation time rather
than parse order, matching a pattern already used elsewhere in this same file).
**Not verified against a real si3k device or a real display** — same standing
limitation as all UI work this session; please exercise the actual button/popup/
grey-text states on real hardware and report back.

## Round 5: 102 control ranges (temperature/humidity) — three real bugs found, two fixed

User: "102 has a very peculiar way to write control intervals... Cross-examine FS
Tool and my application, check what's wrong. It currently doesn't accept values from
range sliders in the DevicePage. Also sync the combobox for settings ranges on that
page and the slider." Traced the full read/write/UI path for 102's control ranges
specifically (102 is unique among the three protocols here — it uses a single raw
"flags byte" scheme, `supportsControlFlags()`, where 212/si3k both use
`supportsControlRanges()` instead, which already worked correctly per-sensor).

### Bug 1 (fixed): the read path never actually populated the sliders

`SerialManager::readControlFlags()` (the only control-range read path 102 actually
takes) read the raw flags byte and emitted `controlRangeReadFinished(Sensors::Flags,
flags, flags)` — and `DeviceStatus`'s handler for that signal, on seeing
`type == Sensors::Flags`, only ever stored the raw byte into `m_controlFlags`
(exposed via `getControlFlags()`, itself dead — grepped, never called from any QML)
and never decoded it into `m_currentRanges[TemperatureIn]`/`[HumidityIn]`, the map
`getControlRangeLower/Upper()` actually reads from. So for 102, `DeviceStatus`'s
notion of the current temperature/humidity range stayed at its default (0, 0)
forever, regardless of what the device actually reports.

Compounding it: nothing in `DevicePage.qml` ever seeded the sliders from
`DeviceStatus` on page load or device connect in the first place — the *only* place
that ever called `sliderTemperature.setBothHandles(...)` from `DeviceStatus` was the
212-only internal/external `TabBar`'s `onClicked` handlers. 102 has no such tab
(hidden entirely for non-212 devices), so 102 had **no path at all**, not even a
manual workaround, to ever show its real current range.

**Fixed**:
- New `AbstractSerialProtocol::decodeControlFlags(uint8_t flags)` virtual (defaulted
  to `{}`, only `Protocol102` overrides it) — the exact inverse of the existing
  `rangesToFlags()` encoder (same boundary tables, `{0,2,8,15,25,30}` for
  temperature / `{0,20,30,50,65,80}` for humidity), turning the raw byte back into
  `TemperatureIn`/`HumidityIn` bounds.
- `SerialManager::readControlFlags()` now also calls `decodeControlFlags()` and
  emits a proper `controlRangeReadFinished(TemperatureIn/HumidityIn, lower, upper)`
  for each — reusing `DeviceStatus`'s existing generic (non-`Flags`) handler for
  those, which already populates `m_currentRanges` correctly, no `DeviceStatus`
  change needed for this part.
- `readControlFlags()` now also emits `allControlRangesReadFinished()` at the end
  (the `supportsControlRanges()` sibling path already did; 102's path never did,
  which is also why the loading popup's progress counter visibly skipped from 3
  straight to 6 in the real session log from a few rounds ago — cosmetic, now fixed
  as a side effect).
- New `Connections { target: DeviceStatus; function onAllControlRangesRead() {...} }`
  block in `DevicePage.qml` that seeds both sliders from `DeviceStatus` once that
  signal fires — the missing initial-seed path 102 never had. Applies to 212 too
  (skipped for si3k, which uses a separate range-table UI entirely): 212 previously
  only got seeded via the manual tab click, so this is a pure improvement there as
  well, not a behavior change to the tab-click path itself (left untouched).

### Bug 2 (fixed): combo and slider were two independent, unsynced controls

`tempCombo` (a 4-option discrete picker) and `sliderTemperature` (continuous, but
constrained by `checkpoints: [2, 8, 15, 25, 30]` to the same 4 boundaries) each
called `DeviceStatus.setControlRange(Sensors.TemperatureIn, ...)` independently, with
no connection to each other — moving one never updated the other. Added a `syncing`
guard flag on `tempCombo` to prevent the two handlers re-triggering each other
indefinitely, then: selecting a combo option now also calls
`sliderTemperature.setBothHandles(...)`; moving the slider to exactly one of the 4
combo boundary pairs now also sets `tempCombo.currentIndex` to match (a slider
position spanning multiple checkpoints, e.g. 2–25, has no combo equivalent and just
leaves the combo alone, which is correct — there's no single combo option to show).

### Bug 3 (found, NOT applied — needs confirmation): control-flags EEPROM address is likely wrong

Cross-referencing FSTool's two 102 control-range code paths:
- Its **read** (`getControlRange()`): `readFlashAddr(0x0A, 0x02, 0x18, 2)` — reads
  **2 bytes** starting at flash address `0x18` — but `controlSettings()` then uses
  **`receivedData[1]`** (i.e., specifically the byte at `0x19`) as the actual mask;
  byte `0x18` itself is read but deliberately never used.
- Its **write** (`writeControlSettings()`): `writeToFlashByte(0x19, ...)` — writes
  directly to `0x19`.

Both of FSTool's paths agree: `0x19` is the real, meaningful control-range-flags
byte; `0x18` is something else FSTool explicitly discards. `Protocol102::getControlFlagsEeprom()`
currently returns **`0x18`** — used for *both* our read (`readControlFlags()`, via
`buildReadEepromCommand`) and write (`buildSetControlFlagsCommand()`, via
`buildWriteEepromCommand`) paths, which is why they're internally self-consistent
(round-trips fine within this app) despite very likely targeting the wrong physical
EEPROM cell — one the device's own firmware doesn't treat as the control-range
setting at all. This would fully explain "doesn't accept values from range sliders":
not a rejected write, just a write to a byte the device doesn't act on, while reads
of that same wrong byte still return *something* self-consistent-looking (matches
`"Control flags read: 0x04 (channels: 3)"` from an earlier real session — a
plausible-looking but, per this finding, likely wrong value).

**Applied on request** — user confirmed no authoritative protocol documentation
exists either way, and approved going with the FSTool cross-reference:
`Protocol102::getControlFlagsEeprom()` `return 0x18;` → `return 0x19;`.

**Verified (all three bugs)**: clean rebuild across `protocol102.cpp/h`,
`abstractserialprotocol.h` (triggered a rebuild of `protocol212.cpp`/`protocolsi3k.cpp`
too, confirming the new defaulted virtual didn't require touching either — they
correctly inherit the empty default), `serialmanager.cpp`, `devicestatus` (unchanged),
and `DevicePage.qml`; offscreen smoke test clean after each change including the
address fix. **Not verified against real hardware** — same standing limitation as
all serial-communication work this session; this is the fix most worth checking
first on a real 102 device, since it's the one with no fallback cross-check beyond
FSTool's own code (no protocol documentation exists for either address).

Address change applied: user confirmed no documentation exists on their end either,
approved going with the FSTool cross-reference as-is.

## Round 6: violations button sizing/failure state, SnapSlider desync bug, error sounds

### si3k violations button: resized, added a distinct "read failed" state

Resized `readViolationsBtn` 80×30 → 120×50. Added a second failure path alongside
last round's "checked, found nothing" (`Данные нарушений не обнаружены`): a genuine
read failure (no/insufficient device response, or wrong protocol active) now shows
`Таблица нарушений не найдена` in the same spot instead. This needed a new signal
end to end, since `Si3kRangeTableHandler::readViolationCounters()`'s two early-return
branches never emitted anything at all before — QML had no way to distinguish
"still waiting" from "already failed":
- `Si3kRangeTableHandler::violationCountersReadFailed()` (new signal,
  `si3ktablehandler.h`/`.cpp`) — emitted in both early-return branches (missing
  si3k protocol; insufficient response size).
- `Si3kTableGateway::violationCountersReadFailed()` (new signal,
  `si3ktablegateway.h`) — the handler itself isn't a QML context property (it lives
  worker-thread-side; only the gateway is exposed to QML), so this is a forwarding
  hop, same shape as every other cross-thread signal already routed through
  `ApplicationContext`.
- `ApplicationContext`: one new `connect(..., Qt::QueuedConnection)` forwarding the
  handler's signal to the gateway's.
- `MainPage.qml`: `tableRight.violationsFailed` (new property, reset alongside
  `violationsChecked` on disconnect/reconnect), a `Connections { target:
  Si3kTableGateway }` block setting it and playing `connectionFailedSound` on
  failure, and the new grey `Text` for the failure state (same position/styling as
  the "found nothing" text, mutually exclusive with it).

### Fixed: SnapSlider losing sync between its two indices after any programmatic seek

User: "The range slider for temperature is failing on si3k when trying to change
it. It just collapses into two points, no bar visible, nothing. It comes back after
selecting a different range in the combobox." Root cause, in `SnapSlider.qml`:
`rightIndex` is declared with a *reactive binding* (`property int rightIndex:
checkpoints.length > 1 ? currentIndex + 1 : 0`) — but `setBothHandles()` directly
*assigns* to `rightIndex` (needed for three-handle mode, where the two ends move
independently), which in QML permanently destroys that property's binding from then
on, for every mode, not just three-handle. Once broken, single-handle mode's own
drag handler (`onReleased`) only ever updated `currentIndex`, leaving `rightIndex`
stuck at whatever it was last explicitly set to. Once the user then dragged past
that stale value, `currentIndex > rightIndex`, making `width` (`xForIndex(rightIndex)
- xForIndex(currentIndex)`) negative — the accent track segment and the handle
Rectangle both have this as their effective width and silently disappear, while the
checkpoint dots (which don't depend on width) keep rendering — exactly the
"collapses into two points" symptom. Selecting a combo option calls
`setBothHandles()` again, which re-syncs both indices correctly, matching "comes
back after selecting a different range."

This isn't si3k-specific in the code — 102 takes the identical single-handle code
path and would hit the same bug under the same sequence (drag after any
`setBothHandles()` call, which now happens routinely: the auto-seed-on-connect and
combo-sync work from a couple of rounds ago both call it) — si3k is just what
surfaced it. **Fix**: the single-handle `onReleased` handler now also explicitly
sets `root.rightIndex = Math.min(nearest + 1, root.checkpoints.length - 1)`,
re-asserting single-handle mode's own invariant (`rightIndex === currentIndex + 1`)
directly rather than relying on a binding that's already gone by the time any
device's slider has been seeded even once.

### Error sound on read/handshake failures

`failedToConnect` already played `connectionFailedSound` (from earlier work).
Added it to the two it was missing: `logsReadFailed` (log download failure) and the
new `violationCountersReadFailed` (added this round, see above). **Scope note**:
individual sub-reads during `updateAllData()` (serial number, firmware, timezone,
etc.) don't have their own failure signals at all currently — they just log an
error and silently return, with no user-visible failure state of any kind. Adding
sound there would mean adding a distinct failure signal to each of those first
(a materially larger change than "add a sound call"), so left out of this round;
flagging in case per-field failure feedback is wanted as a separate, explicit task.

**Verified**: clean rebuild across `si3ktablehandler.cpp/h`, `si3ktablegateway.h`,
`applicationcontext.cpp`, `SnapSlider.qml`, `MainPage.qml`; offscreen smoke test
clean. **Not verified against real hardware/display** — same standing limitation as
all UI/serial work this session.

## Round 7: violations race condition, and two "live edit leaks into read-only display" bugs

### Fixed: violations empty/failed text still didn't actually show (real bug, not untested)

User: "You didn't add text when violations read failed or returned 0 entries." Found
a genuine race, not a missing feature: the "found nothing" `Text`'s visibility was
`tableRight.violationsChecked && !violationsFailed && tableRight.rows === 0`. But
`tableRight.rows` is **already 0 before the read even starts** (the table starts
empty) and `violationsChecked` flips true **immediately on click** (not once a
result arrives) — so that text became visible the instant the button was pressed,
before any real result existed. If the read then genuinely failed,
`violationsFailed` would flip true a moment later, but nothing ever re-evaluated
away from the "found nothing" text the click had already shown, since there was no
signal telling QML "an actual result just arrived" as opposed to "a click just
happened, wait and see."

Root problem: neither `Si3kRangeTableHandler::violationCountersReadFinished` (only
reaches `TableModelViolations::fillFromModel` in C++, never QML directly) nor its
resulting model reset were being used as the trigger — QML was inferring
"completed" from row count, which can't distinguish "not started" from "completed
with 0 rows" without another signal.

**Fixed**: added `Si3kTableGateway::violationCountersReadFinished(int count)`
(forwarded from the handler's full-vector signal via a lambda in
`ApplicationContext`, since the signatures differ — `QVector<...>` can't
signal-to-signal connect to `int`) alongside the existing `violationCountersReadFailed()`
forward. `MainPage.qml` now has a `tableRight.violationsResultReady` property, set
`true` only by these two signals (never by the click itself), and both Text
elements' `visible` conditions now gate on `violationsResultReady` instead of
`violationsChecked`. Reset alongside the other two on disconnect/reconnect.

### Fixed: DevicePage slider/combo edits were live-updating the chart's control-range band

User: "When the combobox or slider for temperature changes, it also changes the
control range displayed on the chart, which is completely incorrect behavior."
Confirmed, traced the exact path: `ApplicationContext::initConnections()` had
**two** sources feeding `DataBridge::onControlRangeReady()` (which drives the
chart's control-range band via `dataBridge.controlRangesUpdated` →
`temp_chart.js`): `SerialManager::controlRangeReadFinished` (correct — an actual
device read) *and* `DeviceStatus::controlRangesChanged` (wrong — fires from
`DeviceStatus::setControlRange()`/`setControlRangeLower/Upper()`, which is exactly
what the DevicePage sliders and combo call on every drag/selection, long before
anything is written to the device). The second connection's own comment said it
was there to "match pre-existing behavior" — a real, if old, bug, not something
introduced this session. **Fixed**: removed the `DeviceStatus::controlRangesChanged`
connection entirely; the chart now only ever updates from confirmed device reads.

### Fixed: the same leak for date/time — display fields jumping to unsaved edits

User: "The same thing applies to time read from device. It also changes when you
set current time via a button, which shouldn't happen as we only care about the
time on the device itself." `DeviceStatus::dateTime` was doing double duty: it's
both the DevicePage date/time input's staged-edit buffer (intentionally, so editing
or clicking "set to computer's time" needs to change it) *and* what
`DisplayScreen.qml`'s live clock and `DevicePage.qml`'s own read-only "Время" field
both bound to directly — so either one immediately jumped to an unsaved edit the
moment the user touched the date/time input or clicked that button, before writing
anything to the device.

**Fixed**: added a new, read-only `DeviceStatus::deviceDateTime` property/signal,
populated *only* by `SerialManager::dateTimeReadFinished` (an actual device read) —
`dateTime` itself is untouched and still gets seeded from the same read (a sensible
starting point for editing), it's just no longer the only thing available to bind
to. `DisplayScreen.qml`'s `currentDateTime` and `DevicePage.qml`'s `timeDisplay`
field now bind to `deviceDateTime` instead; `dateTimeInput`/`setDtNowBtn` are
untouched, still using the staging `dateTime` property as intended.

**Verified**: clean rebuild across `devicestatus.h/cpp`, `applicationcontext.cpp`,
`DisplayScreen.qml`, `DevicePage.qml`; offscreen smoke test clean. **Not verified
against real hardware/display** — same standing limitation as all UI/serial work
this session; the chart/display-freeze-on-edit behavior in particular needs a real
run to confirm, since it can't be exercised meaningfully offscreen.

## Round 8: violations button/text overlap — a real bug in round 7's own fix

User: "The violations button is still not hidden after the error. Also it has
faint grey unreadable text over it." Root cause: `Si3kTableGateway.readViolationCounters()`
is called from **two** places — `readViolationsBtn`'s own `onClicked`, *and*
independently from the main "Загрузить" (download) button's flow
(`btnConnect`'s case 2: `SerialDispatcher.downloadData(); Si3kTableGateway.readViolationCounters()`),
with no dependency on `readViolationsBtn` ever being clicked at all. Round 7's fix
still set the "hide the button" flag (`violationsChecked`, at the time) only inside
`readViolationsBtn.onClicked` — so a result arriving via the download-flow trigger
correctly showed the result text (that part *was* driven by the real
`violationCountersReadFinished`/`Failed` signals) but never hid the button, since
its own click never happened. Button and text ended up rendered on top of each
other — the "faint grey unreadable text" was `AppTheme.textDisabled` (`#bbbbbb`)
sitting on `readViolationsBtn`'s own face.

**Fixed**: `readViolationsBtn`'s `enabled` now checks `!tableRight.violationsResultReady`
directly (the same flag the result text already used, set only by the two real
result signals) instead of a separate, click-only flag — removed the now-redundant
`violationsChecked` property entirely (declaration, its one setter in `onClicked`,
and both resets in the top-level disconnect/reconnect `Connections` block). Also
changed both result texts' color from `AppTheme.textDisabled` (`#bbbbbb`, per the
user too faint to read) to a literal `#444444`, per the user's explicit request.

**Verified**: clean rebuild, no warnings; offscreen smoke test clean. **Not verified
against real hardware/display** — same standing limitation as the rest of this
session's UI work.

## Round 9: device-search performance — port-outer/protocol-inner restructuring + baud recovery

User: search takes 4-5 seconds, wants investigation + optimization, "ask me when
changing interfacing logic." Root cause confirmed with hard numbers on this
machine: `/dev/ttyS0`-`ttyS31` are Linux's 32 legacy phantom UART nodes (always
exist, always fail to open) plus the one real `/dev/ttyUSB0` — exactly matching
the pasted log's 32 `Serial transport error: 6` per protocol attempt. The old
search structure was **protocol-outer, port-inner**: `SerialProtocolDispatcher`
tried each of the 3 registered protocols in turn, and for *each one*,
`SerialConnectionManager::autoSearchComPorts()` re-enumerated and re-opened every
port from scratch — so all 32 dead ports got opened and rejected 3 separate times
per search, despite a port failing to open having nothing to do with which
protocol would be tried on it.

User's response: approved the restructuring, and separately clarified
`connectWithRecovery()`'s original intent (never actually reachable — dead,
commented-out code) was baud-mismatch recovery, asking for it back but "only when
the port is openable and sends data back from the wrong protocol" — i.e., targeted
at ports with real signs of life, not blindly on every failure.

### Implemented: `SerialManager::autoSearchAllProtocols()`

New method, port-outer/protocol-inner: enumerates ports once, and for each port
that opens, tries every registered protocol's handshake (via `setProtocol()` +
the existing `requestData()`/`m_connection->identifyDevice()`) before moving to the
next port. If none match but at least one probe got a non-empty response (as
opposed to timeout/silence), attempts baud recovery once — reusing the existing,
already-correct `SerialConnectionManager::tryRecoverFromSpeedConflict()` verbatim
(switches to 115200, checks, resets to 9600, checks again) rather than writing new
recovery logic. Picks the recovery driver deliberately: `ProtocolSi3k::buildSetBaudRateCommand()`
returns empty (si3k doesn't support baud switching at all), so the scan tracks
which responding candidate *does* support it and uses that one to drive recovery,
rather than whichever protocol happened to be tried last (which, iterating a
`QMap`'s alphabetically-sorted keys, would always have been "si3k" — a no-op every
time). After a recovery attempt (which always resyncs the PC side back to 9600
before returning, success or not), re-scans every candidate once more, since
recovery might have unstuck a different protocol's device than the one used to
drive the attempt itself.

Deliberately scoped to *not* fire this recovery dance for the 32 phantom/silent
ports — only for a port that returned real, non-empty data. That keeps the
expensive path rare (realistically: at most the one real port, if it happens to be
at the wrong baud) rather than adding several extra round trips to every failed
port in the scan.

### `SerialProtocolDispatcher` simplified around the new method

- `searchWithAllProtocols()`: now one `QMetaObject::invokeMethod` call handing the
  *entire* `m_protocolFactories` map to the worker thread, instead of orchestrating
  three separate scans via `setActiveProtocol()` + `connectWithRecovery()`, retried
  from `onFailedToConnect()` via the now-deleted `searchNextProtocol()`.
- `searchNextProtocol()` and `m_pendingProtocols` deleted entirely — nothing else
  referenced either.
- `onFailedToConnect()` simplified to just reset `m_isSearching` and emit — no more
  per-protocol retry-on-failure branching, since the scan itself already tried
  everything before giving up.
- `onDeviceFound()`: now also sets `m_activeProtocol`/`activeProtocolChanged` (from
  `deviceType`, the actual protocol that was just found) — the old design relied on
  `setActiveProtocol()` having been called right before each attempt during the
  scan to keep this in sync, which no longer happens since protocol-switching moved
  entirely worker-side. Also fixes a latent inaccuracy in the old design: `activeProtocol`
  now always reflects the protocol that actually succeeded, not just whichever one
  happened to be mid-attempt.
- `connectWithRecovery()` kept, simplified: still used by `connectToDevice()`'s
  "reconnect to an already-known protocol" path (`WizardStepConnect.qml`) via the
  existing single-protocol `SerialManager::autoSearchComPorts()` — untouched, zero
  risk to that path. Removed the dead `if(!found) { emit failedToConnect(); }`
  branch flagged earlier: `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`'s
  return value only ever reflects whether the call was successfully *queued*, never
  the callee's actual result — that branch could never run; the real result was
  always already delivered via `SerialManager`'s own `deviceFound`/`failedToConnect`
  signals, connected separately.

### Not changed, deliberately

The 150ms per-attempt delay and the timeouts inside `identifyDevice()`/`requestData()`
calls are untouched — the user approved the structural fix and the recovery
behavior specifically, not a general pass over every timing constant. Flagged
these as available further optimizations in the original proposal but didn't
touch them without separate confirmation.

**Verified**: clean rebuild across `serialmanager.h/cpp`, `serialprotocoldispatcher.h/cpp`;
offscreen smoke test clean, no new warnings. **Not verified against real hardware** —
this is the highest-stakes change of this kind so far this session (a real
restructuring of the connect/search flow, not just a constant or a single command
byte) — no way to measure the actual before/after search time or confirm the
recovery path fires correctly against a genuinely baud-stuck device in this
environment. Please time a real search and, if you have a way to reproduce a
stuck-baud device, confirm recovery actually finds it.

## Six-area architecture pass: violations gating, Setup Wizard, versioning, popup border, autostart, daemon deployment

Large follow-up spec (Russian), root-cause-only, no symptom patches. Six areas, all
implemented and verified to the extent possible on this machine. See
`setup-wizard.md`, `versioning.md`, `deployment.md`, `autostart.md` for the full
per-area detail — this entry is a summary + correction of stale claims elsewhere in
this file.

**1. Violations-not-found block for non-si3k devices**: `Si3kTableGateway.
readViolationCounters()` was called unconditionally from `MainPage.qml` (`btnConnect`
case 2) and `WizardStepDownload.qml` — the C++ `dynamic_cast<ProtocolSi3k*>` guard
correctly rejected non-si3k devices, but nothing on the QML side checked device type
before calling, so the failure signal fired (and its result `Text` rendered) for
every device. Both call sites gated on `DeviceStatus.modelDevice === "si3k"`;
`MainPage.qml`'s two result `Text` elements gained the same guard.

**2. Setup Wizard instant-failure bug**: `WizardStepConnect.qml` was calling
`SerialDispatcher.connectToDevice()`, which only does a real multi-protocol scan
while `m_activeProtocol` is empty — otherwise it silently routes into
`connectWithRecovery()`'s narrow single-protocol reconnect. **Correction to an
earlier entry in this file**: the entry above documenting `searchNextProtocol()`'s
removal claimed `connectWithRecovery()` "is still used by `connectToDevice()`'s
'reconnect to an already-known protocol' path (`WizardStepConnect.qml`)" as
correct/intended behavior — this was actually the bug. Fixed: `WizardStepConnect.qml`
now calls `SerialDispatcher.searchWithAllProtocols()` directly (matches
`MainPage.qml`'s already-working button). Compounding bug also fixed at the root:
`SerialTransport::open()` now closes an already-open port before reopening it —
previously nothing guarded against reopening while already open, which fails/misbehaves
per-platform. `SerialProtocolDispatcher` gained no new methods/state.

**3. Version single source of truth**: `CMakeLists.txt`'s `PROJECT_VERSION` → generated
`version.h` → `QApplication::setApplicationVersion()` (`main.cpp`) →
`ApplicationContext.appVersion` (Q_PROPERTY, reads `QCoreApplication::
applicationVersion()`) → `Main.qml` footer + window title. Exe filename versioned via
`OUTPUT_NAME "fs_service-${PROJECT_VERSION}"`. Windows-only `version.rc.in` →
`generated/version.rc` for FileVersion/ProductVersion/ProductName exe metadata.
`fs-service.spec` renames to a fixed name on install (Linux convention); Windows
installer scripts (`build_installer.ps1`, `fs_service.iss`) thread the real versioned
name through three places that previously hardcoded the unversioned literal — found
during plan review, would otherwise have broken `windeployqt` staging and the
installer's shortcuts/uninstall entry outright.

**4. Report popup black border**: mechanical — `ChartsPage.qml`'s `popup` (:391) and
`settingsPopup` (:503) were the only 2 of 5 `Popup{}` declarations in `src/ui/qml/`
still missing `background: Item {}`, same fix already proven on `loadingPopup`/
`StatusPopup.qml`. No style-level cause (`QQuickStyle::setStyle("Fusion")` ordering
in `main.cpp` already confirmed correct).

**5. Autostart**: user confirmed both (a) and (b) when asked to disambiguate.
(a) `Settings::daemonGenReport/daemonGenTable/daemonLaunchGui` defaults changed
`false` → `true` (fresh installs only). (b) New `AutostartManager`
(`src/core/application/autostartmanager.h/.cpp`), QML singleton `Autostart`
(`fs_service.Storage` module), single `osAutostartEnabled` property. Windows: HKCU
`...\Run` registry value via `QSettings::NativeFormat`. Linux: `~/.config/autostart/
fs-service-daemon.desktop`, `Exec=fs_service_daemon --execpath /usr/bin/fs_service`
(wrapper command, not the raw binary). Defaults `true`, reconciled against the real
OS state on every launch (not just on toggle). New 4th checkbox in
`DaemonReportSettingsForm.qml`. Verified end-to-end on Linux (file created/removed
correctly, passes `desktop-file-validate`); Windows registry path unverified (no
Windows machine here).

**6. Daemon "QtCore/QtSerialPort missing"**: RPATH bug, not a code bug — confirmed
empirically via `readelf`/`ldd` on this machine (built binary's RUNPATH was baked to
the *build machine's own* Qt path). Fix: `BUILD_WITH_INSTALL_RPATH TRUE` +
`INSTALL_RPATH "$ORIGIN/../lib"` on both `appfs_service_daemon` and `fs_service`
targets. Purely additive — the existing wrapper scripts' `LD_LIBRARY_PATH` still
takes priority when set. **Verified end-to-end**: staged the built daemon binary plus
its real Qt shared libs into a simulated `/opt/fs_service` layout and ran it directly
with `LD_LIBRARY_PATH` unset — started clean, no missing-library error. This also
means local dev/IDE runs of the raw build-tree binaries now need Qt on
`LD_LIBRARY_PATH` explicitly (previously the old absolute-path RUNPATH happened to
make this work without it) — expected tradeoff for a relocatable install layout, and
already how Qt Creator's own run configurations set things up.

**Verification performed this pass**: clean rebuild after each area, offscreen smoke
test after each, plus the two concrete end-to-end checks above (RPATH/daemon,
autostart `.desktop`). One real regression caught by the smoke test itself: the new
4th checkbox's initial binding evaluation (`checked: Autostart.osAutostartEnabled`)
also fires `onCheckedChanged` → `Autostart.osAutostartEnabled = checked`, and
`AutostartManager`'s first-run guard (originally gated on "value already persisted",
not just "value already matches") let that reentrant write through unguarded,
producing a genuine `QML AppCheckBox: Binding loop detected` warning on first launch.
Fixed by persisting the first-run default in the constructor before QML ever
evaluates the binding, and simplifying the setter's guard to a plain value
comparison — matching `Settings::setDaemonGenReport()` etc.'s existing pattern
exactly (why the other three checkboxes never hit this). Re-verified clean after the
fix. **Not verified**: anything requiring a real Windows machine (popup border
rendering, registry autostart write, Windows exe naming/metadata end-to-end,
`windeployqt`/Inno Setup), and anything requiring real si3k/102/212 hardware
(wizard's actual "device found → setup continues" path — only the "no device
attached, scan runs for real instead of failing instantly" half was checked here).

## Device session lifecycle, logging, Control Range unification, daemon polling lifecycle

Four architecturally-linked areas, all root-cause fixed. See `device-session.md`,
`logging.md`, `daemon-lifecycle.md`, `control-range.md` for full detail.

**1. Journals/Charts stuck disabled after reconnect**: root cause was a cross-thread
race in `SerialProtocolDispatcher::downloadData()` — it read `m_manager->isConnected()`
directly from the main thread with no synchronization (`m_manager` lives on the
worker thread). A stale read after reconnect silently routed `downloadData()` into
`connectToDevice()` instead of `updateAllData()`, so `logsReadFinished()` never
fired. Fixed with a plain `bool m_connected` member on the dispatcher, kept in sync
by its own already-queued signal handlers — no cross-thread read needed at all.
Added `DeviceStatus.dataReady` (backed by `logsReadFinished`, reset in
`resetDeviceStatus()`) as the shared "data actually received this session" source;
`WizardStepDownload.qml` now binds to it directly (its own local copy was never
reset on disconnect at all — a second, worse instance of the same class of bug);
`MainPage.qml`'s broader `dataReceived` (device OR SD-import) now derives its
live-device half from the same property instead of independently re-deriving it.
Also fixed: `LogRepository` had no `clear()` at all (old session's log data
persisted indefinitely after disconnect) — added, wired to
`disconnected`/`failedToConnect` in `ApplicationContext::initConnections()`, emits
`logsTimePeriodChanged` too (easy to miss — `ChartsPage.qml`'s range slider/label
are driven exclusively by that signal). Also fixed a duplicate-connection
accumulation in `SerialManager::setupPollTimer()` (a `connect()` call that lived
inside the function body reran on every reconnect) — moved to the constructor.

**2. Logging**: `~/.fs_service/logs`/`applicationDirPath()/logs` split (Linux/Windows
respectively) was already correct in principle but undocumented and fighting a dead
CWD-relative `QDir("logs")` in `main.cpp` that never did anything — removed. Replaced
an uncaught `throw std::runtime_error` on directory-creation failure with a graceful
`qWarning()`-and-continue fallback. Added `Logger::startSession(launchMode)` writing
a version/timestamp/mode header block at the top of every run, and an explicit
`--launch-mode <daemon|manual>` CLI option (the daemon passes `--launch-mode daemon`
when launching the GUI) replacing the previous device/port-presence inference for
this specific purpose (that inference still exists and still legitimately drives
`m_nogui`, a different concern — not removed). Daemon previously had no logger at
all (only invisible `qDebug` calls under `WIN32_EXECUTABLE TRUE`) — linked the GUI's
existing `utils` library into it and reused `Logger` as-is, plus gave the daemon its
own `version.h.in`/`configure_file()` (same pattern as the GUI, its own independent
single source of truth from its own `CMakeLists.txt` `project(... VERSION 0.1 ...)`).

**3. Control Range 102 vs 212**: confirmed via protocol-level read that 102's
single-segment-only slider restriction was a UI leftover, not a device capability
limit (`rangesToFlags()` already supports arbitrary multi-segment spans against the
same boundary tables `DevicePage.qml` already hardcodes). Unified `tempCombo`
(si3k-only now) and both sliders' `threeHandleMode` (`!== "si3k"` for both, identical
expression) in `DevicePage.qml`. Left `externalSensorBar` 212-only — the one real
capability difference (`Protocol102::integratedControlRange() == true`, confirmed
via `protocol102.cpp`). No backend/protocol changes.

**4. Daemon polling lifecycle**: root cause was `main.cpp` calling
`QCoreApplication::quit()` right after launching the GUI — the daemon process
exited entirely, not just its poll timer. `ApplicationInterface::openApplication()`
also used `QProcess::startDetached()`, which returns no process handle, so even a
surviving daemon process couldn't have detected GUI closure. Fixed: removed the
`quit()` call; `ApplicationInterface` now tracks the launched PID and polls its
liveness on a 2-second `QTimer` (`isProcessRunning()`, platform-specific: Win32
`OpenProcess`+`GetExitCodeProcess` vs. POSIX `kill(pid, 0)`), emitting
`serviceProgramClosed()` once the PID is gone, which `main.cpp` wires to
`dispatcher.startPollTimer()`. **Design correction during planning**: a tracked,
non-detached `QProcess` was considered first and rejected — Qt kills a still-running
child if its `QProcess` wrapper is destroyed while running, which would have tied
the GUI's lifetime to the daemon's (a real regression against "daemon must never be
a hard dependency for the GUI to keep running"). The PID-poll approach keeps both
processes fully independent, exactly as before this fix.

**Verification performed**: clean rebuild after each section (GUI + daemon
together), offscreen smoke test after each (zero new QML warnings throughout).
Concrete end-to-end checks: (a) fresh-install run confirmed `~/.fs_service/logs/logs.txt`
created with the correct startup header (real version, `Start mode: manual`); (b)
daemon run confirmed its own log file/header (`Start mode: daemon`) and its own
`version.h`-sourced version string; (c) a standalone compiled test harness
(`ApplicationInterface` + a real `QProcess`/`QTimer`, no daemon `main()` needed)
confirmed `serviceProgramStarted`/`serviceProgramClosed` fire correctly across three
consecutive launch/close cycles with a short-lived dummy process standing in for the
GUI. **Not verified**: anything requiring real si3k/102/212 hardware (the actual
Journals/Charts reconnect cycle against a live device, the daemon's real
`deviceFound` → launch path, Control Range slider behavior against real device
writes) or a Windows machine (the `applicationDirPath()/logs` path, the
`isProcessRunning()` Win32 branch) — all flagged explicitly rather than assumed.

## CRITICAL: EEPROM 102 corruption bug — forensic analysis + fix

Full analysis in `eeprom-102-forensics.md`; protocol reference in
`eeprom-102-protocol.md`; test design in `eeprom-102-testing.md`. Summary:

**Root cause (CONFIRMED)**: `SerialManager::writeMeasureInterval()`/
`writeStartDelay()` had no protocol-capability guard (unlike `writeControlRange()`,
which correctly checks `hasControlRange()` per field) — they unconditionally built
and sent an EEPROM write using whatever address the active protocol reported, for
every protocol, on every `writeAllSettings()` call. `Protocol102::
getMeasureIntervalEeprom()`/`getStartDelayEeprom()` both returned `0x00` — an
unresearched placeholder shared with two other never-implemented 102 fields (its
read side for these two fields was stubbed to return an empty `QByteArray()`), not a
real address. `DevicePage.qml`'s single, model-ungated "Записать настройки" button
reads `intervalField.contents`/`delayField.contents` unconditionally even though
those fields are hidden for 102 (`enabled: DeviceStatus.modelDevice === "si3k"`) —
`parseInt("")` on their always-empty `text` is `NaN`, which Qt/QML's standard
JS-to-C++-`int` marshalling coerces to `0` (ECMAScript `ToInt32(NaN) = 0`). Net
effect: **every** "apply settings" click on a connected 102 device — regardless of
what the user actually changed — silently sent `F0 EA E5 08 00 00 08` (write value
`0x00` to EEPROM address `0x00`) twice.

**Cross-referenced against the reference implementation**
(`/home/leonidas/programming/qt_projects/FSTool`, read-only, not modified): its 102
write path performs exactly one write (control-range mask byte to `0x19`) and never
writes to address `0x00` for any device, under any operation (confirmed via an
exhaustive grep of every `writeToFlashByte`/`createCommand(0x08,...)` call site in
its source). Frame format, checksum algorithm, and the value-before-address byte
ordering all matched between the two codebases exactly — ruling out several other
hypothesized discrepancy classes (byte order, checksum, framing) before landing on
this one. What is *not* independently confirmed by either codebase: the precise
physical meaning of EEPROM address `0x00` on real 102 hardware — flagged as HIGH
CONFIDENCE, not CONFIRMED, in the forensics doc; the core finding (an unconditional,
unguarded write to an unresearched placeholder address, which FSTool never performs)
stands regardless of that one open detail.

**Fix (minimal, matches the existing `hasControlRange()` guard pattern)**: added two
independent flags, `AbstractSerialProtocol::supportsMeasureInterval()` /
`supportsStartDelay()` (both default `true`, matching 212/si3k which both have real
addresses and working reads; kept separate rather than one combined flag since a
protocol could plausibly support only one of the two fields), overridden to `false`
in `Protocol102`; guarded `SerialManager::writeMeasureInterval()`/`writeStartDelay()`
each with its own flag. No command IDs, addresses, checksums, or other protocol
constants changed anywhere. `DevicePage.qml` was deliberately **not** touched — the
backend guard alone is sufficient (it doesn't matter what garbage value ends up in
`DeviceStatus.measureInterval`/`startDelay` for 102 if `SerialManager` refuses to
act on it), and fixing at that layer protects every current and future caller, not
just this one button.

**Regression tests added**: `tests/serial/test_protocol102_eeprom.cpp` (new —
first test target in this project), via a new `tests/CMakeLists.txt` wired into the
root `CMakeLists.txt` (`option(BUILD_TESTING ON)` + `enable_testing()` +
`add_subdirectory(tests)`). Uses a `TestableSerialManager` mock (overrides the newly
`virtual` `SerialManager::sendCommands()` to record instead of touching a real
transport — no `SerialTransport`/`SerialConnectionManager` changes needed). 9 tests,
all passing; **verified the tests actually catch the bug** by temporarily removing
the guard and re-running (2 tests failed, both reporting the exact `cmd=0x08,
address=0x00` corruption pattern), then restored the fix and re-confirmed green.

**Real device**: NOT written to at any point during this investigation or fix — not
possible from this environment (no hardware attached), and explicitly prohibited by
the task until the fix was proven safe via static analysis + mock-based tests
regardless. Manual verification on real hardware is a decision for the user once
they've reviewed this analysis, not something performed here.

## Windows-only "1943 to 1943" log date-range / empty chart

Full analysis in `windows-epoch-forensics.md`. Summary: `long` was used throughout
the log-timestamp pipeline for Unix epoch-second values — 8 bytes on Linux (LP64),
only 4 bytes on Windows (LLP64). Traced end-to-end from `LogRepository::
setLogTimePeriod()`'s narrowing (`quint64` from `Data::LogPoint::timestamp` → `long`)
through to `getLogsStartTime()`/`getLogsEndTime()` (the exact `Q_INVOKABLE long`
getters `ChartsPage.qml`'s `formatRangeTime()` calls to build the displayed date
range). **Empirically verified the mechanism** (not just reasoned about it):
temporarily narrowed those two getters to `qint32`, fed a real timestamp
(3,000,000,000) through the real `setLogData()` path, and got back
`-1294967296` — the exact two's-complement-wrapped value this class of bug
produces. The empty chart is very likely the same root cause: `cutLogData()`'s
filter bounds are computed from the same corrupted `m_logStartTime`/`m_logEndTime`,
so a wrapped value no longer brackets the real per-point timestamps and every point
gets filtered out.

**Fix**: `long` → `qint64` everywhere in the pipeline (`data_structures.h`'s
`Inspection`, `LogRepository`'s start/end time state + both getters +
`setLogTimePeriod()`/`formatDuration()`, `SerialManager::m_lastLogStartTime`,
`AbstractSerialProtocol::parseInspectionDateTime()` and all three protocol
overrides, `LogProcessor`'s six duration calculators for consistency). No command
IDs, protocol bytes, or device data formats changed.

**Also found during the audit** (same session, same investigation): `Protocol212::
parseLogs()` was missing a `static_cast<uint8_t>` cast before shifting a signed
`char` that `Protocol102::parseLogs()` already has — fixed to match, though
confirmed to have zero observable effect today (only bits 0-3 of the result are
ever tested, unaffected by the sign-extension either way). And: only `ProtocolSi3k`
makes 8 separate per-byte serial round trips to read its log's start/end date
(102/212 both embed it in the main log response instead) — a failed/timed-out byte
read used to be silently zero-padded with no logging at all; added warning logs so
a future Windows test run will show directly whether this is happening, without
changing the existing 70ms/800ms timeouts or the fallback behavior itself (per the
same "don't touch serial timing without verified justification" discipline as the
EEPROM-102 investigation).

**"Windows connects slower"**: diagnosed, not fixed — confirmed zero
`Q_OS_WIN`-conditional code exists anywhere in the serial connection/transport
layer, so this is very likely inherent to Windows' COM-port enumeration/driver-stack
latency (more phantom ports + slower per-port open, multiplied by this codebase's
existing multi-port × multi-protocol × per-port-timeout scan cost) rather than a
bug in this codebase. Not fixed, since changing scan/probe timeouts without a real
Windows machine to verify against would repeat exactly what the EEPROM-102
incident's process was designed to prevent.

**Tests added**: `tests/storage/test_log_timestamp_types.cpp` (new) — feeds a
timestamp beyond `INT32_MAX` through the real `LogRepository::setLogData()` path
and asserts it round-trips exactly; verified this test actually catches the
regression the same way as the EEPROM tests (temporarily narrowed the getters,
confirmed the exact `-1294967296` failure, restored, re-confirmed green). Neither
this test nor the daemon's own copy of these protocol files (untouched — it has no
log-display/chart functionality, so this bug class doesn't manifest there) needed
real hardware or a Windows machine.

## Application icon slot + HelpPage device links

**Icon**: `resources/icon.png` is a recognized-but-not-repo-included file — see
`docs/claude/app-icon.md` for the full mechanism and CMake reconfigure caveat.
First attempt used a QML `icon:` property directly on `Main.qml`'s `Window`;
confirmed at runtime (both here and via an isolated `qml` test) that neither
`Window` nor `ApplicationWindow` actually have a scriptable `icon` property in this
Qt version — switched to the correct mechanism, `QApplication::setWindowIcon()` in
`main.cpp`.

**HelpPage links**: added a new `"link"` block type to `HelpBlock.qml` (rich-text
`Text` with `onLinkActivated: Qt.openUrlExternally(...)`, matching the file's own
documented "adding a new type means one branch here" extension pattern) and three
new device-named sections in `HelpContent.qml` ("102", "212", "si3k"), each with one
link block to the corresponding ccbox.ru page. The two existing `"[Название
раздела]"` placeholder sections were left in place — not part of this request.

## HelpPage cleanup + SD card model-selector removal

**HelpPage**: removed the two leftover empty "[Название раздела]" placeholder
sections from `HelpContent.qml` (the ones the prior entry above deliberately left
alone) and renamed the three device sections from "102"/"212"/"si3k" to
"ТМФЦ-102"/"ТМФЦ-212"/"СИ3-К" per explicit user request.

**SD card page**: removed the `CustomComboBox` model selector from
`SDCardPage.qml` entirely, per user request ("All SD cards are proposed to be
equally coded"). Confirmed via code reading that this is true for *decoding*
(`Protocol102`/`Protocol212::parseLogs()` are structurally identical, and the SD
container format has no model-identifying marker), but the removed selector also
drove which PDF/table *report template* got activated downstream
(`ExportManager::setActiveTable`/`setActivePdf`, genuinely different between
102/212) — asked the user directly rather than assuming; confirmed answer: always
use the "102" template for SD imports, no selector of any kind. Implemented as a
fixed `readonly property string sdReportModel: "102"` on `SDCardPage.qml`, passed
to `SDManager.readFile()` in place of the old combo box value; no C++/backend
changes needed since `ApplicationContext`'s existing SD wiring already just reads
back whatever model string `readFile()` was called with. `readButton`'s anchor
was re-pointed from the removed column to `cardStatusRow.bottom`. Known, accepted
tradeoff: a card actually written by a real 212 device now gets a 102-template
report. See `docs/claude/sd-card.md`'s "QML page" section for the full writeup.

Unrelated to this task but discovered blocking the build: `resources/{save,load,
stats,journal,menu-burger}.png` were present in git but missing from the working
tree (deleted on disk, uncommitted) — `src/ui/CMakeLists.txt`'s `ICON_FILES` list
references them unconditionally, so the build failed at the `qrc_icon_resources`
step until they were restored via `git checkout -- resources/*.png`. Not
investigated further (predates this task; nothing in this session's history
explains the deletion) — flagging here in case it recurs.

Verified: full rebuild clean, `ctest` 2/2 passing (both existing suites,
unaffected by this QML-only change), offscreen smoke run with zero new
warnings/errors from either changed file.

## Application icon: two real bugs found and fixed

User reported the icon still didn't show up after adding `resources/icon.png`.
Two independent bugs, both confirmed by instrumenting `main.cpp` with temporary
debug logging (reverted after each was confirmed fixed):

1. **The supplied file was WebP content saved with a `.png` name.** `file
   resources/icon.png` → `RIFF (little-endian) data, Web/P image, lossless, with
   alpha, 3840x3840`. This Qt 6.11.0 install (`~/Qt/6.11.0/gcc_64/plugins/
   imageformats/`) has no `libqwebp` plugin (only `gif`/`ico`/`jpeg`/`pdf`/`svg`),
   so `QIcon(":/...")` silently returned a null icon — no crash, no visible error,
   confirmed directly via `appIcon.isNull()` logging (`true`). Fixed by
   losslessly re-decoding the file with Pillow (`Image.open(...).save(...,
   format='PNG')` — verified identical pixels/size/mode before and after, only the
   container format changed) then, per the user's follow-up ("compress the icon
   file to at least 256x256"), downscaling the re-encoded image to 256×256 with
   `Image.resize((256,256), Image.LANCZOS)`. Both steps applied directly to the
   user-supplied file's own pixel data — no new artwork was generated.
2. **`main.cpp` was loading the wrong resource path.** `QIcon(":/icon.png")` —
   wrong the entire time this feature existed, just never noticed because a
   missing/null icon and a wrong-path icon look identical (silent no-op fallback
   to the platform default), and no real `resources/icon.png` existed yet to
   expose it. `qt_add_resources()` derives each file's embedded qrc path from its
   location relative to the repo root, so `../../resources/icon.png` (from
   `src/ui`) becomes `qrc:/resources/icon.png` — matching how every other asset
   here is already addressed (`SideBar.qml`'s `"qrc:/resources/save.png"` etc.),
   not `qrc:/icon.png`. Confirmed by dumping the actual embedded tree at startup
   via `QDirIterator(":/", QDirIterator::Subdirectories)` — `:/resources/icon.png`
   was there, `:/icon.png` was not. Fixed the one call site in `main.cpp` and its
   comment (see `docs/claude/app-icon.md`, "How it's wired" / "Image format
   requirements" for the full writeup).

Verified with `appIcon.isNull()`/`availableSizes()` logging: after both fixes,
`isNull(): false`, `sizes: QSize(256, 256)` — then the debug logging was removed
and a final clean rebuild + `ctest` (2/2) + offscreen smoke run confirmed nothing
regressed.

## Interactive chart not resizing correctly

User report: ChartsPage's chart only renders correctly at the window's initial
size or fullscreen, wrong at any intermediate resize. Root cause: `createChart()`
in `temp_chart.js` had `responsive: true, maintainAspectRatio: true`, which makes
Chart.js install its own internal aspect-locked resize listener *in addition to*
the page's own pre-existing manual one (`ResizeObserver` on `#myChart` +
`updateCanvasSize()` + `chart.resize()`, needed because Chart.js's internal
listener isn't reliable inside a QtWebEngine view — same quirk family as
`docs/claude/chartjs-windows.md`). Two uncoordinated resize mechanisms racing for
control of the same canvas, no guaranteed ordering between them — explains the
size-dependent correctness. Fix: `responsive: false, maintainAspectRatio: false`,
matching `renderExportChart()`'s already-working sibling options exactly (that
path never had this bug). See `docs/claude/chart-resize.md` for the full writeup.

Verified via rebuild clean + `ctest` 2/2 (JS-only change, embedded via `qrc`, no
C++/QML touched) — **not** verified via an actual live resize test: no
`xdotool`/`wmctrl` available in this environment to drive one, and the chart only
constructs once real log data exists (device/SD import), which an unattended
offscreen smoke run doesn't reach. Flagged explicitly for the user to confirm
visually.

**Follow-up**: the `responsive:false` fix above then made the chart go blank on
resize instead (reappearing only "by chance" or when a checkbox was toggled).
Root cause: `updateCanvasSize()`'s `canvas.width = ...`/`canvas.height = ...`
write clears the canvas immediately (standard HTML canvas behavior), but the
redraw that's meant to follow it, `chart.resize()`, goes through Chart.js's
animation system (`animation: { duration: 300 }` is set) — deferred via
`requestAnimationFrame`, not synchronous. A resize event landing within that
300ms window (routine during a drag) clears the canvas again before the prior
animated redraw finishes, so the chart never completes a frame. The
checkbox-toggle path never hit this because it already calls
`chart.update({ duration: 0 })` (synchronous, no animation). Fix: added the same
`chart.update({ duration: 0 })` call right after `chart.resize()` in
`updateCanvasSize()`. See `docs/claude/chart-resize.md`'s "Follow-up" section.
Verified the same way as the first fix (rebuild clean, `ctest` 2/2) — same live
visual-test gap, flagged the same way.

**Follow-up 2**: user then reported needing two resizes before the chart caught
up. Root cause: `updateCanvasSize()` ran synchronously on every single
`ResizeObserver` tick, and a continuous drag fires many in quick succession;
reading `getBoundingClientRect()` immediately on a given tick can catch the
WebEngineView's viewport mid-reflow, so the last tick of one drag could measure a
stale size, only corrected by the next drag's ticks observing the by-then-settled
layout. Fix, per the user's explicit request: debounce with a 200ms trailing
timer (`scheduleCanvasResize()`, `setTimeout`/`clearTimeout`) before calling
`updateCanvasSize()` — same idiom as `ChartsPage.qml`'s existing 300ms
`rangeUpdateTimer`. `scheduleSave()`'s own direct `updateCanvasSize()` call
(triggered by new data, not dragging) was left as-is. See
`docs/claude/chart-resize.md`'s "Follow-up 2" section. Verified the same way as
the prior two fixes (rebuild clean, `ctest` 2/2) — same live visual-test gap.

## Application icon: system-level icons (Windows exe, Linux desktop/RPM)

User: the runtime window icon (fixed earlier this session) was correct, but "the
in-system icon that shows up on the desktop or in a folder" wasn't — and asked
for every icon the app needs to come from the same `resources/icon.png`. Found
two separate, pre-existing gaps (both already flagged as known gaps in the deploy
READMEs, just not fixed until now):

1. **Windows `.exe` had no embedded icon at all** — `version.rc.in` never had an
   `ICON` resource statement, so Explorer/taskbar/Alt-Tab showed the generic
   default. Windows `ICON` resources need a real `.ico` container, not a
   `qrc`-embedded PNG, so generated `resources/icon.ico` from `resources/icon.png`
   (Pillow, multi-size: 16/24/32/48/64/128/256) and committed it as a plain
   asset — **not** regenerated at build time, since no PNG→ICO tool can be
   assumed present on an arbitrary Windows build machine; regenerate by hand if
   `icon.png` changes (exact command in `docs/claude/app-icon.md`). Root
   `CMakeLists.txt` now computes an `IDI_ICON1 ICON "..."` line
   (`if(EXISTS resources/icon.ico)`-guarded) substituted into `version.rc.in` via
   the existing `WIN32`-only `configure_file()` call. Verified the substitution
   itself in isolation (a standalone `configure_file(@ONLY)` test, since this
   machine can't compile the actual `WIN32` branch) — produced valid RC syntax,
   no leftover `@...@` placeholders. Also added `fs_service.iss`'s
   `SetupIconFile=` (installer wizard's own icon / Add-Remove-Programs entry),
   `#if FileExists(...)`-guarded the same way. Shortcuts in `[Icons]` needed no
   change — they already default to the target exe's own icon.
2. **`build_rpm.sh` referenced the wrong filename entirely** —
   `resources/app-icon.png` (never existed) with a silent fallback to
   `resources/journal.png` (an unrelated toolbar icon) if missing. Fixed to
   reference the actual `resources/icon.png` and fail loudly (not silently
   substitute the wrong image) if it's absent — the `.desktop`
   file's `Icon=fs-service` / `fs-service.spec`'s install-to-icon-theme path were
   already correctly wired, only the source filename was wrong.

Updated `docs/claude/app-icon.md`'s "Scope" section (previously explicitly said
these two weren't covered) and both `deploy/*/README.md`'s "Icon" sections to
match. Verified: full rebuild + `ctest` 2/2 on this Linux machine (the `WIN32`
block is inert here by construction); RC substitution verified in isolation as
above. **Not verified**: an actual Windows build producing an exe with the icon
visible in Explorer, or a real `rpmbuild` run — no Windows machine and no `rpmbuild`
invoked here, flagged the same way prior deploy-script work in this session was.

**Discovered along the way, fixed with the user's explicit go-ahead**: `.gitignore`
had three overly-broad, pre-existing patterns (`*.png`, `*.sh`, `fs_service*`/
`FS_service*`) silently swallowing real source files as untracked — including
`resources/icon.png`/`icon.ico` themselves (meaning this whole icon fix would
have silently reverted to "no icon" on a fresh clone or in CI), plus
`deploy/linux/build_rpm.sh`, `deploy/windows/fs_service.iss`,
`deploy/linux/fs-service-wrapper.sh`, `deploy/linux/fs-service-daemon-wrapper.sh`,
`src/services/reports/catall.sh` — all real, hand-authored files, none of them
build output. (Already-tracked files with the same names, e.g. `resources/
save.png`, were unaffected — gitignore rules don't apply retroactively to files
already in the index, which is exactly why this had gone unnoticed.) Fixed:
- `*.png` → kept (protects against stray/generated PNGs elsewhere), plus
  `!resources/**/*.png` to exempt real assets.
- `*.sh` → removed outright — every `.sh` file found in the repo was legitimate
  hand-authored source, none looked like generated/build output.
- `fs_service*`/`FS_service*` → anchored to repo root (`/fs_service*`,
  `/FS_service*`) so they still catch what they were actually for (a stray
  root-level build binary, or `FS_Service.ini`/`fs_service.png` — both already
  tracked, confirmed via `git log`) without matching nested paths like
  `deploy/windows/fs_service.iss`.
`git add`ed (not committed) `.gitignore` plus the 4 originally-flagged files
(`resources/icon.png`, `resources/icon.ico`, `deploy/linux/build_rpm.sh`,
`deploy/windows/fs_service.iss`) per the user's explicit choice. The 3 other
now-visible files (`fs-service-wrapper.sh`, `fs-service-daemon-wrapper.sh`,
`catall.sh`) were left unstaged — out of the scope the user actually approved.
