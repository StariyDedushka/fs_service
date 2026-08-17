# UI Architecture Analysis (for Setup Wizard planning)

Source: `src/ui/qml/*.qml`, `src/ui/CMakeLists.txt`. Generated for planning a new
"Setup Wizard" flow. No source was modified while researching this doc.

## Build/module setup

- `src/ui/CMakeLists.txt` builds a static library target `ui` via
  `qt_add_qml_module(ui URI fs_service.UI VERSION 1.0 ...)`.
- Output dir: `${CMAKE_CURRENT_BINARY_DIR}/fs_service/UI`.
- All 23 QML files under `qml/` are listed individually under `QML_FILES`
  (`DaemonPage.qml` is appended via a second `QML_FILES` line — cosmetic only,
  same module). **New wizard QML files must be added to this list manually.**
- No C++ files (`.h`/`.cpp`) live in `src/ui/` itself — this target is QML-only.
  It links against `uiplugin` (a separate target, presumably where the
  C++/QML-registered types such as `SerialDispatcher`, `DeviceInfo`, `Settings`
  live — not investigated further here) plus `Qt6::WebEngineQuick`,
  `Qt6::WebChannel`, `Qt6::Multimedia`, `Qt6::Quick`.
- No `pragma Singleton` QML type is part of the real module. The one hit,
  `qml/serial-factory.meta.qml`, is explicitly a QtCreator autocomplete hint
  file ("Не добавляйте его в ресурсы!" — do not add to resources) and is not
  in `QML_FILES`; it is not a real singleton and not usable at runtime.
- Also bundles sound (`error.wav`, `success.wav`, `click1.wav`, `click2.wav`),
  chart (Chart.js + qwebchannel + html2canvas + jspdf under `charts/`), a
  recolor fragment shader, two fonts (`Technology.ttf`, `Segment7-4Gml.otf`),
  and toolbar icon PNGs (save/load/stats/journal/menu-burger) as Qt resources.

## Navigation architecture

- `Main.qml` is the root `Window` (1200x680, min 1000x360).
- Top nav is a `QtQuick.Controls` `TabBar` (`id: topBar`) containing five
  `CustomTabButton`s (Главная/MainPage, Журналы и графики/ChartsPage,
  Устройство/DevicePage, Автозапуск/DaemonPage, Помощь/HelpPage). A commented-out
  "Отчеты" (Reports) button is present but disabled/dead.
- Page switching is done with a **`StackLayout`** (`id: stack`), not a
  `StackView`/`Loader`. All five page components (`MainPage`, `ChartsPage`,
  `DevicePage`, `DaemonPage`, `HelpPage`; `ReportsPage` is commented out) are
  instantiated **simultaneously as children of the StackLayout** and switching
  is just `stack.currentIndex = pageIndex`, driven from each tab button's
  `onClicked: loadPage(pageIndex)` which calls the top-level
  `function loadPage(pageIndex)` in `Main.qml`. There is no push/pop history,
  no transition/animation between pages, no per-page `Loader` (i.e. all pages
  are always alive/instantiated, just hidden).
- Two tab buttons are gated by state exposed from `MainPage`:
  `btnCharts.enabled: mainPage.dataReceived`, `btnDevice.enabled: mainPage.connected`.
  These booleans are set via `Connections { target: SerialDispatcher }`
  handlers inside `MainPage.qml` (`onLogsReadFinished`, `onDeviceFound`,
  `onDisconnected`, `onFailedToConnect`).
- **`SideBar.qml` exists but is dead code** — it is not imported/instantiated
  anywhere in `Main.qml` or any other qml file (grep confirms zero usages
  outside its own file). It implements an expand/collapse right-docked
  rectangle with `StackedIconButton`s (burger/save/load/journal/stats) but is
  currently orphaned.

## Existing pages

- `MainPage.qml` — main dashboard: device connect button/state machine,
  `DisplayField`s for read device parameters (serial, firmware, etc.), sound
  effects on connect success/fail, and a `loadingPopup` (`Popup`) showing a
  multi-step "reading device data" progress sequence (see Dialogs section).
- `ChartsPage.qml` — journal/report view; renders charts via an embedded
  WebEngine view (`charts/page.html` + Chart.js) fed through QWebChannel; has
  a slide-in settings `Popup`.
- `DevicePage.qml` — shows/edits device configuration read from the connected
  unit (serial number, firmware version, etc.) using `DisplayField`s and
  device-model-specific layout (imports `fs_service.Storage/Services/Sensors`).
- `DaemonPage.qml` — settings page for the background "autostart" daemon:
  three `LabeledCheckbox`es bound to `Settings.daemonGenReport` /
  `daemonGenTable` / `daemonLaunchGui`, each with a hint `Text` underneath.
  Good structural reference for a simple "options list" wizard step.
- `HelpPage.qml` — stub placeholder, just a yellow `Rectangle` with a
  centered "Помощь" (Help) `Text`. Not implemented.
- `ReportsPage.qml` — stub, an empty `Item { id: root }`, 7 lines total. Its
  tab button in `Main.qml` is commented out; effectively unused/unfinished.

## Reusable components

- `BouncyButton.qml` — button with `btnState` (int, likely idle/hover/press/loading
  states), click sound (`clickSoundSource`), rounded-corner aliases
  (`topLeftRadius`, etc.), `soundVolume`. Used as the main "Connect" action
  button on `MainPage`. Good base for a wizard's Next/Back/Finish buttons.
- `StackedIconButton.qml` — icon button with `source` alias and a `clicked()`
  signal; applies a recolor shader effect (`targetColor`, `threshold`). Good
  for compact icon-only wizard nav (e.g. close/cancel).
- `CustomTabButton.qml` — `required property string btnTextContent`,
  `btnChecked` alias; used only inside `TabBar`s. Could be repurposed for a
  step-indicator tab strip but not a true stepper widget.
- `CustomComboBox.qml` — `dataModel` (var/array), `rectWidth`/`rectHeight`,
  `isDown`, signal `selectedItemChanged(index)`; a styled dropdown with a
  custom `Popup`-based list. Reusable for wizard form fields with fixed choices.
- `CustomRangeSlider.qml` — `fromValue`/`toValue` (0..1 normalized handles),
  `minRange`, signal `rangeChanged()`; dual-handle range slider for numeric
  range input (e.g. control-range setup step).
- `SnapSlider.qml` — `checkpoints` (array), `currentIndex`/`rightIndex`,
  `threeHandleMode`, `rangeMin`/`rangeMax`, signal `rangeChanged(from, to)`;
  a slider that snaps to discrete checkpoint values, single- or dual-handle.
  Larger/more complex than `CustomRangeSlider`; useful for a step selecting
  among preset values.
- `LabeledCheckbox.qml` — `labelText`, `checked`, `labelWidth`, `fontSize`,
  `checkboxScale` aliases, signal `active()`. Simple label+checkbox row, used
  three times as-is in `DaemonPage.qml` — directly reusable for wizard toggle
  options.
- `LabeledField.qml` — `labelText`, `labelWidth`, `borderColor`,
  `fieldMaxLength`, `fieldValidator`, readonly `contents`, `changeable`
  (maps to `readOnly`), signal `edited()`. Label+text-field row; base building
  block for text/numeric wizard form fields.
- `DisplayField.qml` — read-only labeled value display (`labelText`,
  `contentsText`, styling props `rectBorderColor`/`rectColor`/`rectRadius`);
  used heavily on `MainPage`/`DevicePage` for showing read device values —
  useful for a wizard "review/confirm" summary step.
- `DateInput.qml` — masked date entry (`##.##.####`), `placeholder`,
  `autoAdvance`, `dateValue`, `formattedDate`, `rawValue`, `storageObject`;
  signals `dateChanged`, `dateStringChanged`, `dateAccepted`. Full custom
  masked-input implementation, largest non-display component (11.7 KB).
- `DateTimeInput.qml` — same pattern as `DateInput` but for
  `##.##.#### ##:##`; signals `dateTimeChanged`, `dateTimeStringChanged`,
  `dateTimeAccepted`.
- `LcdLabel.qml` / `LcdSign1.qml` / `LcdSign2.qml` / `SevenSegmentDisplay.qml`
  / `DisplayScreen.qml` — decorative "LCD/7-segment" numeric display widgets
  used for showing live sensor/device readings; not form inputs, unlikely to
  be needed in a wizard.
- `TableIntervals.qml` / `TableViolations.qml` — data tables for
  logs/violations display; not directly relevant to a wizard flow.

## Dialogs/Popups found

No `Dialog`, `StackView`, `SwipeView`, or anything named "wizard" exists
anywhere in `src/ui/qml/`. `grep -rniE "dialog|popup|stackview|swipeview|wizard"`
only turns up:

- **`MainPage.qml` `loadingPopup`** (lines ~322-380+) — the closest existing
  analog to multi-step wizard UI. A modal `Popup` that slides in
  (`y`/`opacity` animated with `Behavior`), tracks a `counter` property
  incremented by ~9 `Connections` handlers (`onTimezoneReadFinished`,
  `onDateTimeReadFinished`, `onIntervalReadFinished`, ... `onLogsReadFinished`),
  each updating `popupText.text` to describe the current step and driving a
  progress bar (`value: loadingPopup.counter / 9.0`, comment flags this magic
  number as needing manual updates). Auto-closes via `Timer` after completion,
  with a "sequence of named steps + progress fraction" pattern worth reusing
  or generalizing for a wizard.
- **`ChartsPage.qml`**: two `Popup`s — one slide-in overlay (same
  y/opacity-animation idiom as `loadingPopup`) and a `settingsPopup` for chart
  export settings (`closePolicy: Popup.NoAutoClose`, manual `.open()`/`.close()`).
- **`CustomComboBox.qml`**: its dropdown is implemented as a `Popup` (that's
  the "popup" hits from grep) — not a dialog pattern, just its own control internals.

No modal `Dialog { }` element (`QtQuick.Controls Dialog`) is used anywhere.

## Styling conventions — UPDATED (macOS-inspired redesign, 2026-08-17)

**A shared design-token singleton now exists: `src/ui/qml/AppTheme.qml`** (`pragma
Singleton`, plain `QtObject`). This superseded the "no shared theme" gap noted below —
kept here for history since the reasoning ("would need a shared palette") turned out
correct. Registered via `set_source_files_properties(qml/AppTheme.qml PROPERTIES
QT_QML_SINGLETON_TYPE true)` in `src/ui/CMakeLists.txt` (Qt's automatic `pragma
Singleton` detection did not fire for this module — see `implementation-notes.md` for
the debugging story). Referenced directly as `AppTheme.<token>` from any file in the
`fs_service.UI` module without an import (same-directory implicit visibility, like any
other component in `qml/`).

Tokens (macOS-inspired: light neutral surfaces, one blue accent used sparingly, subtle
borders, no heavy shadows/gradients):
```
accent, accentDark, accentSoft
success, successSoft, danger, dangerSoft
surface, surfaceMuted, surfaceAlt, surfaceAltBorder, border
textPrimary, textSecondary
radiusCard (12), radiusControl (8)
fontPageTitle (22), fontSectionTitle (16), fontBody (14), fontSecondary (13), fontCaption (12)
spacingXSmall (4), spacingSmall (8), spacingMedium (16), spacingLarge (24)
animationFast (120ms), animationNormal (200ms)
```
Consumed by: the Setup Wizard (all 8 files), `Main.qml`, `MainPage.qml` (excluding the
two data tables and their adjacent read/write/violations buttons, deliberately left
untouched per explicit instruction), `ChartsPage.qml`, `DevicePage.qml`, `DaemonPage.qml`,
`HelpPage.qml`, and shared components `BouncyButton`, `CustomTabButton`,
`CustomComboBox`, `LabeledField`, `LabeledCheckbox`, `DisplayField`,
`DaemonReportSettingsForm`, `SnapSlider`, `CustomRangeSlider`. Since it's one singleton,
changing a token's value cascades everywhere at once — this is now the actual
single-source-of-truth mechanism the earlier draft of this doc said the project needed.

- No `Material`/`Universal` style import — controls remain custom-styled (unchanged),
  now themed via `AppTheme` instead of ad hoc hex.
- `Main.qml`'s `TabBar` gained an animated sliding accent-colored underline
  (`tabIndicator`, bound to `topBar.itemAt(topBar.currentIndex)`, `Behavior on x/width`)
  — the only new UI-chrome element added project-wide in this pass.
- `BouncyButton.qml` gained an opt-in `accentStyle: false` property: default (false)
  keeps the original neutral white/gray look pixel-identical (still what the Wizard's
  own Back/Next/Finish buttons render, since they don't set it); `accentStyle: true`
  gives a solid `AppTheme.accent` fill with white text, applied to exactly one "primary
  action" button per screen (not every button — deliberately keeps one clear call to
  action per screen instead of turning the whole UI blue).
- Custom fonts `Technology.ttf`/`Segment7-4Gml.otf` still LCD-display-only, untouched.
- `DisplayScreen.qml`/`LcdSign1/2.qml`/`SevenSegmentDisplay.qml`/`LcdLabel.qml`
  (skeuomorphic device-readout widgets) deliberately left unthemed — they mimic a
  physical device display, not general app chrome.

## Gaps for wizard

- **No wizard/multi-step container exists.** Page navigation uses a flat
  `StackLayout` with manual `currentIndex` assignment from tab buttons — there
  is no `StackView` (push/pop with transitions), no `SwipeView`, and nothing
  step-indexed beyond the top tab bar. A wizard needs its own internal
  step-navigation mechanism; nothing here can be reused directly for
  linear step progression, though `StackLayout` or `SwipeView` (unused so far
  but available via `QtQuick.Controls`) would be a natural fit consistent
  with the existing `StackLayout` idiom in `Main.qml`.
- **No modal `Dialog` type is used anywhere** — only ad hoc `Popup`s with
  hand-rolled slide/fade animations (`loadingPopup`, `ChartsPage` popups).
  If the wizard is meant to run as an overlay/dialog rather than a full page,
  the `loadingPopup` slide-in idiom (animated `y`/`opacity` via `Behavior`)
  is the only precedent to imitate; there's no generic reusable "AppDialog"
  component to build on — one would need to be authored.
- **No step-indicator/progress-stepper component.** The closest thing is the
  progress bar inside `MainPage`'s `loadingPopup`, driven by a manually
  incremented `counter` compared against a hardcoded step count (`/ 9.0`,
  flagged in a comment as fragile) — not a reusable/generic pattern, would
  need generalizing (e.g. `currentStep`/`totalSteps` properties) for wizard use.
- **No shared visual theme/singleton** (see Styling section) — a wizard
  introduced today would either have to hardcode matching hex colors or the
  team should add a `Theme.qml`/`pragma Singleton` first for consistency.
- **`SideBar.qml` is unused dead code** — if the wizard is meant to be reachable
  from a persistent side/burger menu (the sidebar has save/load/journal/stats
  icons already stubbed), it currently is not wired into `Main.qml` at all and
  would need to be both instantiated and extended (e.g. an icon for
  "Setup Wizard").
- **`ReportsPage.qml` and `HelpPage.qml` are stubs** — confirms this codebase
  tolerates placeholder pages checked into the module list, so a
  work-in-progress `SetupWizardPage.qml` stub could follow the same pattern
  (add to `CMakeLists.txt` QML_FILES, wire a disabled/hidden tab button first).
- Form building blocks (`LabeledField`, `LabeledCheckbox`, `CustomComboBox`,
  `DateInput`/`DateTimeInput`, `CustomRangeSlider`/`SnapSlider`) are solid and
  directly reusable for wizard step content — the gap is purely in
  **navigation chrome** (step container, back/next/progress, transitions),
  not in form controls.
