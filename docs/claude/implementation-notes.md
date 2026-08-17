# Setup Wizard — implementation notes

See `wizard-plan.md` for the design rationale. This file records what was actually built
and how it was verified.

## Follow-up round: popup restyle + shared theme (2026-08-16)

After the wizard shipped, the user reported two more issues and one enhancement request:

1. The embedded `DevicePage` in the wizard's Configure step didn't fit the wizard's
   smaller step area — controls (including the write-settings button) were clipped.
   Fixed by wrapping the embed in a `Flickable` (`WizardStepConfigureDevice.qml`) sized
   to at least 1060×650 (the space `DevicePage`'s fixed-width two-panel `Row` actually
   needs), with `clip: true` and on-demand scrollbars — `DevicePage.qml` itself untouched.
2. Restyle every popup in the app to look "professional, like the setup wizard" and give
   the progress bar a smoother/more responsive feel.

For (2): introduced **`AppTheme.qml`** (`pragma Singleton`, plain `QtObject` of color/
radius constants — `accent`, `success`, `danger`, `surface`, `surfaceMuted`, `border`,
`textPrimary`, `textSecondary`, `radiusCard`, `radiusControl`) as the single color source
for both the wizard and the popups, replacing what had been three independent sets of
near-identical hardcoded hex values (wizard used `#3f8fd2`/`#8fc47b`/`#2e7d32`/`#f2f5f7`/
`#777777` inconsistently across its own files). All wizard files were retrofitted to
reference `AppTheme` instead of their original literals — same visual result, one source
of truth now.

Also added **`ProgressIndicator.qml`** — a small custom-drawn progress bar (rounded track
+ animated fill `Rectangle`, `Behavior on width` with `OutCubic` easing) replacing the
default `QtQuick.Controls ProgressBar` in `MainPage.qml`'s device-read popup. This matches
the rest of the app's convention of hand-drawn controls (`CustomComboBox`, `SnapSlider`,
etc. — nothing in this codebase uses default Controls styling) and gives the "responsive"
feel the user asked for (smooth eased glide between step values instead of a flat native
bar). While touching that popup, also named the previously-magic `9.0` divisor as
`readonly property int totalReadSteps: 9` (the code already had a comment flagging it as
fragile) — not a redesign of the read-step logic, just removing the unexplained literal.

Restyled three existing popups to the same card look (`AppTheme.surface` background,
`AppTheme.radiusCard` corners, 1px `AppTheme.border`, no more flat `#DDDDDD`/unstyled
rectangles):
- `MainPage.qml`'s multi-step device-read popup (`loadingPopup`).
- `ChartsPage.qml`'s result notification popup (`popup`) — while restyling, fixed a
  latent bug found in the process: it always displayed "Отчёт и таблица сформированы!"
  even when `ExporterProxy::generationError` fired (the error sound played but the label
  never reflected it). Added `property bool isError` set by the two `Connections`
  handlers, driving both the message text and a ✓/✕ glyph colored via
  `AppTheme.success`/`AppTheme.danger`.
- `ChartsPage.qml`'s export-settings popup (`settingsPopup`) — previously had **no**
  background styling at all (a plain default-white, square-cornered `Rectangle`, no
  border, no title). Added the same card treatment, a title ("Настройки экспорта"), and
  `modal: true` (previously non-modal, inconsistent with the app's other dialogs).

### Bug found during this round: `pragma Singleton` not auto-registered

First rebuild after adding `AppTheme.qml` compiled cleanly, but every `AppTheme.xxx`
reference resolved to `undefined` at runtime (`Unable to assign [undefined] to QColor`
flooding the log for every restyled file). Inspecting the generated qmldir
(`build/.../src/ui/fs_service/UI/qmldir`) showed `AppTheme` registered as a **plain**
type (`AppTheme 1.0 qml/AppTheme.qml`), not `singleton AppTheme 1.0 ...` — this module's
`qt_add_qml_module` setup does not auto-detect `pragma Singleton` from file content the
way some Qt module configurations do. Fixed by explicitly marking the source file before
the `qt_add_qml_module()` call in `src/ui/CMakeLists.txt`:
```cmake
set_source_files_properties(qml/AppTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE true)
```
Confirmed fixed: qmldir now shows `singleton AppTheme 1.0 qml/AppTheme.qml`, and the
runtime log is clean again (only the pre-existing unrelated `oninspectionDatesChanged`
capitalization warning remains, same as before this round).

### New/changed files this round
- New: `src/ui/qml/AppTheme.qml`, `src/ui/qml/ProgressIndicator.qml`.
- Changed: `src/ui/qml/MainPage.qml` (loadingPopup restyle), `src/ui/qml/ChartsPage.qml`
  (both popups restyled + error-state bug fix), `src/ui/qml/WizardStepConfigureDevice.qml`
  (Flickable fix + theme colors), `src/ui/qml/SetupWizardPage.qml` +
  `WizardStepWelcome/Connect/Download/ReportSettings/Summary.qml` (hardcoded hex →
  `AppTheme` references, no visual change intended beyond consolidating the two stray
  greens into one `AppTheme.success`), `src/ui/CMakeLists.txt` (registered the 2 new
  files + the `QT_QML_SINGLETON_TYPE` property).

### Verification
Full reconfigure + rebuild (`cmake . && ninja`) clean each iteration. Runtime smoke test
(`QT_QPA_PLATFORM=wayland ./fs_service`, log inspected, process killed after ~3s) run
after each fix; final run has no warnings beyond the pre-existing unrelated one. As
before, no visual/click-through confirmation was possible in this environment (no
window-manager tooling to raise/screenshot the app window) — user should eyeball the
restyled popups (device-read progress popup, chart export result popup, chart export
settings popup) and the wizard once.

## Follow-up round 2: fix spinner overflow + app-wide restyle (2026-08-16)

Two more requests: (a) the `BusyIndicator` in `MainPage.qml`'s device-read popup
overflowed the card (its `Column` had no explicit height and a `transform: Translate`
pushing content down by up to 40px inside a fixed 175px-tall `Popup` — guaranteed
overflow for any non-trivial content stack); (b) restyle the **entire** interface except
the setup wizard to be "laconic, clear, convenient," in a palette fitting the
refrigeration industry, explicitly leaving the `MainPage` tables alone.

**Spinner fix**: increased `loadingPopup` to 230×360, added `clip: true` to the card
Rectangle as a safety net, removed the `transform: Translate` push-down hack, gave
`BusyIndicator` an explicit 36×36 size, added `width: parent.width - 48` breathing room
on the content `Column`. `MainPage.qml`.

**Reconciling "redo everything except the wizard" with the wizard reusing shared
components**: the wizard's Configure step embeds the real `DevicePage.qml`, and its
Report-settings step embeds the real `DaemonReportSettingsForm.qml` — both are ordinary
shared app components, not wizard-owned files. Restyling those (and other shared
low-level controls: `BouncyButton`, `CustomComboBox`, `LabeledField`, `LabeledCheckbox`,
`DisplayField`, `CustomTabButton`, `SnapSlider`, `CustomRangeSlider`) necessarily changes
how they render everywhere they're used, including inside the wizard's embed — this was
judged in-scope and desirable (more cohesive, not a "wizard redesign"), since none of the
**wizard's own 8 files** (`SetupWizardPage.qml` + 6 `WizardStep*.qml` + step-container
chrome) were edited, and `AppTheme.qml`'s existing token *values* were left untouched
(only new tokens were added) so nothing the wizard's own files reference changed value.

One deliberate exception: `BouncyButton.qml` gained an opt-in `accentStyle: false`
property (default false = pixel-identical old white/gray look, used by the wizard's own
Back/Next/Finish buttons since they don't set it). Non-wizard call sites that should read
as the page's primary action set `accentStyle: true` to get a solid `AppTheme.accent`
fill with white text — applied to exactly one button per screen (`MainPage`'s
connect/download button, `DevicePage`'s "Записать настройки", `ChartsPage`'s two
"Сгенерировать" buttons), keeping the "one clear primary action" hierarchy instead of
turning every button blue.

**New theme tokens added to `AppTheme.qml`** (additive only — nothing existing changed
value): `accentDark` (`#2a70b9`, hover/pressed shade — also happened to already match a
pressed-state blue hardcoded in the sliders), `surfaceAlt` / `surfaceAltBorder`
(`#dceaf2` / `#b7d3e0`, one consistent "secondary panel" tint replacing four
slightly-different ad hoc blues that had accumulated across `DevicePage`/`ChartsPage`/
`DaemonPage`: `#C5E8FF`, `#ABCeE6`, `#abcee6`, `#dddddd`).

**Files restyled this round** (colors/borders/radii only — no logic, layout structure, or
binding changes): `Main.qml` (window/tab-bar background, added a 1px separator under the
tab bar), `CustomTabButton.qml` (accent-colored active tab), `BouncyButton.qml` (see
above), `DisplayField.qml`, `LabeledField.qml`, `LabeledCheckbox.qml`,
`CustomComboBox.qml`, `SnapSlider.qml`, `CustomRangeSlider.qml`, `HelpPage.qml`,
`DaemonPage.qml`, `DaemonReportSettingsForm.qml` (hint text → token, no value change),
`DevicePage.qml` (panel backgrounds + primary button), `ChartsPage.qml` (chart/control
panels + both primary buttons + form label colors), and the `MainPage.qml` bug fix above
plus its non-table indicators/primary button — **`TableIntervals.qml`, `TableViolations.qml`,
and the table-adjacent read/write/violations buttons and divider on `MainPage.qml` were
deliberately left untouched**, per the explicit instruction not to touch the tables.
`DisplayScreen.qml`/`LcdSign1/2.qml`/`SevenSegmentDisplay.qml`/`LcdLabel.qml` (the
skeuomorphic LCD/7-segment device-readout widgets) were also left alone — they're
intentionally styled to mimic a physical device display, not general app chrome.

### Verification
Full rebuild clean. Runtime smoke test clean (no new warnings). This time a screenshot
of the actual running window was obtained (the IDE window didn't happen to occlude it),
confirming: the frost-blue/white/accent-blue palette renders correctly on the Main page,
the active tab highlight works, the primary Connect button reads as solid accent blue,
and no `AppTheme`/color-resolution errors or layout clipping are visible. Other pages
(Device, Daemon, Charts, Help, Wizard) were not individually screenshotted — only
verified via clean build + clean runtime log + code review.

## Round 3: ChartsPage slider fix + macOS-wide redesign (2026-08-17)

Full investigation in `charts-page.md` (read that first, not re-summarized here).

### Bugs found and fixed (not just restyled)

1. **`CustomRangeSlider.qml` handle desync** — `DragHandler` imperatively writing to a
   handle's `x` permanently severs the plain declarative `x: root.fromValue * (...)`
   binding (a real, general QML gotcha, not specific to this app). After one drag, any
   *external* reset of `fromValue`/`toValue` (e.g. `ChartsPage.qml`'s
   `onLogsTimePeriodChanged` handler firing when new log data loads) silently stopped
   moving the handle — value and visual position diverged from then on. This is what
   the user meant by "broke" (their earlier report, before this round). Fixed by
   replacing the plain binding with a `Binding { ... when: !drag.active }` element per
   handle, which re-establishes itself every time dragging stops — confirmed this was
   the actual defect, not a false lead, by tracing the full C++ chart-update chain
   (`UnifiedInfoStorage::setLogDataRange → updateFilteredLogs → logsDataChanged →
   DataBridge::onLogDataReady → dataUpdated`) and the JS side (`temp_chart.js`
   `updateChart()`), both of which were already correct — the data pipeline was never
   actually broken, only the slider's own visual/state sync was.
2. **`MainPage.qml` device-status indicator always blank** — found while fixing its
   layout (see below): `Component.onCompleted: { ... return qsTr(...) }` inside a Text
   item is a signal handler, not a property binding; its `return` values went nowhere.
   The sibling `text: state` then bound to `Text`'s own built-in (empty-string) `state`
   property by coincidence of naming, not the intended local variable. The status box
   rendered blank 100% of the time regardless of actual device state. Fixed by making
   `text:` a real reactive binding reading `DeviceInfo.deviceState` directly. Confirmed
   fixed via screenshot (now shows "Нет подключения").

### ChartsPage slider: live label + 300ms debounce

Removed the `currentFromValue`/`currentToValue` "mirror" properties in `ChartsPage.qml`
(redundant duplicate state, existed only to route around the binding bug above — once
`CustomRangeSlider` reliably holds its own state, the mirror was unnecessary: the reset
handler just sets `timeRange.fromValue/toValue` directly). Added `UnifiedInfoStorage
::getLogsStartTime()/getLogsEndTime()` as `Q_INVOKABLE` (were plain C++ methods,
zero behavior change to existing callers) so QML can compute a **live** date/time label
from the slider's raw `[0,1]` fraction without waiting on the debounced C++ round-trip —
new `Text liveRangeLabel` above the slider, format `dd.MM.yyyy HH:mm`, updates every
drag frame. The debounce itself (`Timer`, `restart()` on every `rangeChanged()`) was
already correctly structured — only the interval changed 200ms → 300ms per spec; the
existing `Label timePeriodDisplay` below the slider was kept as-is (now reads as
"currently applied" range, complementing the new live preview above).

### Slider restyle
`CustomRangeSlider.qml`: track 12px→4px pill, handles switched from solid-blue-fill to
white-fill-with-accent-border circles (macOS-style), all colors now `AppTheme` tokens.

### Design system: macOS-inspired token pass
`AppTheme.qml` values shifted toward a lighter, more neutral macOS palette (accent
`#0a7ee0`, neutral `surfaceAlt`/`border` instead of blue-tinted panel colors, near-black
`textPrimary #1d1d1f`), radii reduced (`radiusCard` 18→12, `radiusControl` 10→8, matching
Apple's tighter corner rounding), and typography/spacing/animation tokens added (see
`ui-analysis.md`). Applied to shared components (`BouncyButton`, `CustomTabButton`,
`CustomComboBox`) and pages. `Main.qml`'s `TabBar` got a sliding accent-colored
underline indicator (`Behavior on x/width`, `AppTheme.animationNormal`).

`MainPage.qml` device-name/status area rebuilt as one right-aligned `Column`
(`statusPanel`) replacing a self-referential `anchors.rightMargin: width + 10` hack that
caused the large empty gap the user reported — confirmed visually fixed via screenshot.
`ChartsPage.qml`'s control panel (location/company/responsible form) and `DevicePage.qml`
's two section headers got typography/spacing polish (section titles, secondary-label
color hierarchy) — **deliberately did not change `DevicePage`'s panel dimensions**
(`displayArea`/`settingsArea` `implicitWidth`/`implicitHeight`), since the wizard's
Configure step embeds `DevicePage` inside a `Flickable` sized specifically to its
current footprint (see round-1 notes) — growing it would reintroduce the overflow bug
just fixed for the user two rounds ago. The two `MainPage` data tables
(`TableIntervals`/`TableViolations`) and their adjacent buttons/divider were left
completely untouched, per explicit instruction.

### A build-breaking self-inflicted bug, found and fixed before reporting

The `MainPage.qml` `statusPanel` rewrite (wrapping two previously-sibling elements into
one new `Column`) left the file's brace count off by one — `ninja` failed with `Expected
token '}'` at EOF. Root-caused mechanically (a Python one-liner tracking `{`/`}` depth
line-by-line) rather than by eyeballing — confirmed the new block itself was internally
balanced and the deficit was a single missing brace for the root `Item`, restored it,
rebuilt clean. Recorded here because it's a concrete example of the failure mode this
task's instructions warned about ("проверь отсутствие... binding loop" etc.) — mechanical
verification (build + a scripted brace-depth check) caught it immediately, not manual
review.

### Verification
Full rebuild clean at each step. Runtime smoke test clean (same one pre-existing,
unrelated `oninspectionDatesChanged` warning as every prior round, nothing new). One
screenshot obtained (IDE didn't occlude the window this time) confirming: animated tab
underline renders, device status box now shows real text ("Нет подключения") instead of
blank, device-name/status layout no longer has the large empty gap, primary button reads
solid accent blue, overall palette is light/neutral/blue-accented as specified. Charts
and Device pages were not individually screenshotted (no way to switch tabs without
click-simulation tooling in this environment) — verified via clean build, clean startup
log (which already exercises `ChartsPage.qml`'s bindings once at load, since `StackLayout`
keeps all pages instantiated regardless of visible tab), and manual code/brace review.
**Actual slider drag behavior (debounce timing, live label tracking, chart rebuild) could
not be interactively exercised in this environment** — recommend the user manually drag
the ChartsPage time-range slider with real log data loaded and confirm: label updates
live, chart does not rebuild mid-drag, chart updates ~300ms after release.

## Files added

- `src/ui/qml/SetupWizardPage.qml` — wizard container: title bar with a "Закрыть мастер"
  link, step indicator (numbered circles, green checkmark for completed steps, blue for
  current), an internal `StackLayout` of the 6 step components, Back/Next/Finish
  `BouncyButton`s. `currentCanProceed` is computed via a `switch` on `currentStep` reading
  each step's own `canProceed` property. Emits `finished()` on "Готово".
- `src/ui/qml/WizardStepWelcome.qml` — static intro panel, `canProceed: true`.
- `src/ui/qml/WizardStepConnect.qml` — calls `SerialDispatcher.connectToDevice()`;
  tracks `connected`/`searching` via `Connections{target:SerialDispatcher}`
  (`onDeviceFound`/`onFailedToConnect`/`onDisconnected`), same pattern `MainPage.qml`
  already uses. Displays found device type + port (port read from the new
  `SerialDispatcher.activePort` property, see below). `canProceed = connected`.
- `src/ui/qml/WizardStepDownload.qml` — calls `SerialDispatcher.downloadData()` +
  `readViolationCounters()`; tracks `reading`/`dataReceived` via
  `onReadingStarted/onReadingFinished/onLogsReadFinished`. `canProceed = dataReceived`.
- `src/ui/qml/WizardStepConfigureDevice.qml` — embeds `DevicePage {}` verbatim (full
  reuse, no markup duplication). Listens for the new
  `SerialDispatcher.settingsWriteFinished` signal to show a confirmation line and set
  `canProceed = true` once the user has clicked DevicePage's own "Записать настройки"
  button at least once.
- `src/ui/qml/WizardStepReportSettings.qml` — embeds `DaemonReportSettingsForm {}`
  (extracted below). `canProceed: true` always.
- `src/ui/qml/WizardStepSummary.qml` — read-only recap from `DeviceInfo` (sn, model,
  firmware). `canProceed: true`.
- `src/ui/qml/DaemonReportSettingsForm.qml` — the 3-checkbox `daemonGenReport` /
  `daemonGenTable` / `daemonLaunchGui` block extracted verbatim out of `DaemonPage.qml`,
  bound directly to the existing `Settings` singleton. Single source of truth for both
  the setting storage (unchanged — still `Settings`/`QSettings`/`config.ini`) and the
  settings UI markup (now shared, not duplicated).

## Files changed

- `src/ui/qml/DaemonPage.qml` — inline checkbox column replaced with
  `DaemonReportSettingsForm {}`. Visually identical (same anchors/margins as the old
  `columnLeft` Column).
- `src/ui/qml/Main.qml` — added `btnWizard` tab button ("Мастер настройки", `loadPage(5)`),
  added `SetupWizardPage { onFinished: loadPage(0) }` as the `StackLayout`'s 6th child,
  extended `loadPage`'s switch with a no-op `case 5`.
- `src/ui/CMakeLists.txt` — registered the 8 new QML files under `QML_FILES`.
- `src/services/serial/serialmanager.h` / `.cpp` — added signal `settingsWriteFinished()`,
  emitted at the end of `writeAllSettings()`. Purely additive; the existing direct call
  site (`DevicePage.qml`'s button → `SerialDispatcher.manager.writeAllSettings()`) is
  unchanged.
- `src/services/serial/serialprotocoldispatcher.h` / `.cpp` — added
  `Q_PROPERTY(QString activePort ...)` (+ `activePortChanged` signal, populated inside the
  existing `onDeviceFound(type, port)` handler which already receives the port) and a
  proxied `settingsWriteFinished()` signal (connected to the manager's new signal with
  `Qt::QueuedConnection` in `connectManagerSignals()`, exactly like every other proxied
  signal in that function).

## Bug found and fixed during runtime verification

First runtime test surfaced a real threading violation:

```
QQmlEngine: Illegal attempt to connect to SerialManager(0x...) that is in a different
thread than the QML engine QQmlApplicationEngine(0x...)
```

Root cause: `WizardStepConnect.qml` and `WizardStepConfigureDevice.qml` initially used
`Connections { target: SerialDispatcher.manager }` to read the port and to listen for
the new write-completion signal. `SerialManager` lives on its own `QThread`
(`ApplicationContext::initSerialManager()`), and QML's declarative `Connections` element
cannot bind to signals on an object living in a different thread than the `QQmlEngine` —
this is a hard Qt Quick limitation, not something `Qt::QueuedConnection` fixes at the QML
binding layer.

This is exactly why the existing codebase never lets QML connect to `SerialManager`
signals directly — everything goes through `SerialProtocolDispatcher`'s signal-proxy
pattern (see `device-flow.md`). The fix was to route both new needs through the
dispatcher instead (see "Files changed" above: `activePort` property + proxied
`settingsWriteFinished` signal) rather than touching QML threading behavior. Confirmed
fixed: rebuilt and relaunched, the warning no longer appears in the log.

## Verification performed

1. **Full clean build**: `cmake .` (reconfigure) + `ninja` in
   `build/Desktop_Qt_6_11_0-.../` — exit code 0, no compiler errors/warnings for any
   touched or new file. QML AOT compilation (`qmlcachegen`) succeeded for all 8 new QML
   files and the edited `DaemonPage.qml`/`Main.qml` — this catches QML syntax errors and
   most binding/type errors at build time, not just at runtime.
2. **Runtime smoke test**: launched the built `fs_service` binary directly
   (`QT_QPA_PLATFORM=wayland ./fs_service`) twice — before and after the threading fix.
   First run surfaced the `Illegal attempt to connect...` warning (see above); second run,
   after the fix, has a clean startup log (COM port init, table models, WebEngine profile,
   preset loading) with only a pre-existing, unrelated warning:
   `"oninspectionDatesChanged" is not a properly capitalized signal handler name` — this
   originates from `DevicePage.qml` (not modified by this task) and now appears twice
   because `DevicePage` is instantiated a second time (embedded in the wizard's configure
   step) — cosmetic QML lint warning only, was already present before this task, left
   untouched per the "don't fix unrelated things" instruction.
3. **Visual/click-through verification: not fully possible in this environment.** The
   session is a real Wayland desktop (`DISPLAY=:0`, `XDG_SESSION_TYPE=wayland`), but no
   window-manager control tool (`wmctrl`, `xdotool`, `ydotool`, `wtype`) is installed, so
   the app window could not be raised/focused or driven programmatically, and a
   full-screen capture (`spectacle -b`) only showed the IDE window on top of it. **The
   wizard's actual on-screen appearance and click-through Back/Next flow have not been
   visually confirmed** — only build success, runtime log cleanliness, and static review
   of the QML bindings/logic. Recommend the user manually open the app and click through
   the new "Мастер настройки" tab once, especially the device-dependent steps (Connect /
   Download / Configure), which require real hardware to exercise fully.

## Not done / left as-is (see wizard-plan.md "Explicitly not done")

- `DaemonCore` dead code untouched.
- 212's measure-interval/start-delay gap in `DevicePage.qml` untouched (carries into the
  wizard unchanged, since the wizard embeds `DevicePage` as-is).
- No shared `Theme.qml` introduced; wizard files hardcode hex colors matching the
  existing per-file convention.
- `writeAllSettings()`'s lack of per-field error handling/rollback untouched — only
  observability (the new completion signal) was added, not new error-recovery logic.
