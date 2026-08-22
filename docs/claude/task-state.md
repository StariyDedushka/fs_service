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
project with its own version number, not mentioned in the request, left as-is.
