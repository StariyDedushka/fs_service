# Setup Wizard — implementation plan

Status: **implemented** (see `implementation-notes.md` for build/verification results).
Read `architecture.md`, `device-flow.md`, `existing-settings.md`, `ui-analysis.md` first —
this file only adds the wizard-specific decisions on top of that research.

## Goal

A guided, linear flow: connect to device → read current parameters → configure/apply
control ranges & device settings → configure daemon/report auto-launch settings → summary.
Reuses 100% of existing business logic (`SerialProtocolDispatcher`, `SerialManager`,
`Settings`, `UnifiedInfoStorage`/`DeviceInfo`) — the wizard is a **new QML navigation
layer only**, plus one small additive C++ signal for write-completion feedback.

## Steps chosen (and why)

1. **Welcome** — static intro text. No existing precedent needed.
2. **Connect** — reuses `SerialDispatcher.connectToDevice()` (searches all registered
   protocols) exactly like `MainPage.qml`'s connect button. Tracks local `connected`
   state via the same `Connections{target:SerialDispatcher} onDeviceFound/onFailedToConnect/
   onDisconnected` pattern already used in `MainPage.qml` — not a new pattern.
   `canProceed = connected`.
3. **Download** — reuses `SerialDispatcher.downloadData()` + `readViolationCounters()`
   (same two calls `MainPage.qml`'s "Загрузить" button makes). Required (not skippable)
   because the configure step needs real current values (control ranges, interval, etc.)
   as a baseline — writing blind zero/default values would be unsafe. `canProceed =
   dataReceived` (via `onLogsReadFinished`, same signal `MainPage.qml` uses for its own
   `dataReceived`).
4. **Configure device** — embeds the existing `DevicePage.qml` component **verbatim,
   unmodified**, as step content. It already contains the full settings form (control
   ranges, date/time, interval/delay, inspection date) AND the "Записать настройки" button
   that calls `SerialDispatcher.manager.writeAllSettings()`. Zero UI duplication. To let the
   wizard know the write succeeded (previously fire-and-forget, no signal existed —
   see `device-flow.md` "Gaps" section), added one additive signal:
   `SerialManager::settingsWriteFinished()`, emitted at the end of
   `SerialManager::writeAllSettings()`. `canProceed` becomes true once that signal fires
   at least once.
5. **Report/daemon settings** — the task's "which reports to generate on daemon trigger /
   open program after" requirement maps to the **already-existing** `Settings.daemonGenReport`
   / `daemonGenTable` / `daemonLaunchGui` properties, currently only editable on
   `DaemonPage.qml` (see `existing-settings.md` — there is no separate/duplicate concept
   to invent). To avoid two divergent UI copies of the same three checkboxes, extracted
   the checkbox column out of `DaemonPage.qml` into a new reusable component
   `DaemonReportSettingsForm.qml`; `DaemonPage.qml` now instantiates it (visually
   identical, zero behavior change) and the wizard step instantiates the same component.
   Single source of truth stays `Settings` (QSettings/`config.ini`); now also a single
   source of truth for the *UI*. `canProceed = true` always (plain preference toggles).
6. **Summary** — read-only recap (serial number, firmware, model) pulled from
   `DeviceInfo`/`UnifiedInfoStorage` (already-populated, no new state). "Готово" (Finish)
   emits `SetupWizardPage.finished()`, which `Main.qml` handles by switching back to the
   Main tab (`loadPage(0)`) — this is "corretly complete the process": leaves the app in a
   normal navigable state, doesn't quit/reset anything else.

## Navigation container

`SetupWizardPage.qml` — new file, added as a 6th page in `Main.qml`'s existing
`StackLayout` (flat always-instantiated pages, matching the app's established pattern —
no `StackView`/`Loader` introduced, see `ui-analysis.md` "Gaps for wizard"), reachable via
a new always-enabled `CustomTabButton` "Мастер настройки" appended after "Помощь".
Internally the container has its own step indicator (small numbered circles, no reusable
stepper existed — built fresh, minimal) + its own `StackLayout` for the 6 step components
+ Back/Next/Finish `BouncyButton`s. `canProceed` per step is read from each step
component's own `property bool canProceed` via a switch on `currentStep` (each step is a
self-contained Item exposing that one property — a tiny informal "interface", not a base
class, consistent with how the rest of the codebase uses duck-typed QML components).
Back is always enabled except on step 0 (nothing here can corrupt state — going back just
re-shows a step, no destructive action is taken automatically).

## New files

- `src/ui/qml/SetupWizardPage.qml` — wizard container/chrome.
- `src/ui/qml/WizardStepWelcome.qml`
- `src/ui/qml/WizardStepConnect.qml`
- `src/ui/qml/WizardStepDownload.qml`
- `src/ui/qml/WizardStepConfigureDevice.qml` — embeds `DevicePage {}`.
- `src/ui/qml/WizardStepReportSettings.qml` — embeds `DaemonReportSettingsForm {}`.
- `src/ui/qml/WizardStepSummary.qml`
- `src/ui/qml/DaemonReportSettingsForm.qml` — extracted from `DaemonPage.qml`.

All flat in `src/ui/qml/` (no subdirectory) — matches existing convention and avoids QML
module implicit-import complications with nested directories.

## Changed files

- `src/ui/qml/DaemonPage.qml` — inline checkbox column replaced by
  `DaemonReportSettingsForm {}` instantiation. Visual output unchanged.
- `src/ui/qml/Main.qml` — one new tab button, one new `StackLayout` child, `onFinished`
  handler wired to `loadPage(0)`.
- `src/ui/CMakeLists.txt` — 8 new files added to `QML_FILES`.
- `src/services/serial/serialmanager.h` / `.cpp` — added `signals: void
  settingsWriteFinished();`, emitted at the end of `writeAllSettings()`. No other behavior
  change; existing direct call site (`DevicePage.qml`'s button →
  `SerialDispatcher.manager.writeAllSettings()`) is untouched.

## Explicitly not done (out of scope / would be unrelated refactors)

- Not touching `DaemonCore` (confirmed dead code, unrelated).
- Not fixing the `SerialProtocolDispatcher::deviceFound(type)` proxy dropping `port` — the
  wizard reads port off `SerialDispatcher.manager`'s own `deviceFound(type,port)` signal
  instead, no dispatcher change needed.
- Not exposing 212's measure-interval/start-delay in `DevicePage.qml` (a pre-existing UI
  gap unrelated to the wizard) — since the wizard embeds `DevicePage` as-is, this gap
  carries over unchanged, consistent with "reuse, don't redesign".
- Not adding a shared `Theme.qml` — wizard files hardcode hex colors matching the existing
  ad hoc per-file convention (see `ui-analysis.md`), since introducing a theme singleton
  project-wide is a larger unrelated change.
- Not touching `writeAllSettings()`'s lack of per-field error handling/rollback — only
  added a completion signal (observability), not new error-recovery logic that doesn't
  exist today.
