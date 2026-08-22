# Cross-platform UI — architecture and constraints

Living reference. Covers the Windows 10/11 + Linux hardening pass: a single QML UI
architecture (no platform-forked UI), the checkbox HiDPI fix, and the theme/font
consolidation. For the diagnosed Chart.js Windows rendering bug specifically, see
`chartjs-windows.md`. Read this before adding new UI or "fixing" something that looks
platform-specific — the fix is very likely still cross-platform.

## Architecture: one QML UI, no platform branches

`fs_service` has exactly one QML UI tree (`src/ui/qml/`), loaded identically on every
platform via `engine.loadFromModule("fs_service.UI", "Main")`. There is **no**
`Qt.platform.os` branching anywhere in the app's own code (confirmed by a whole-repo
grep — the two hits that exist are inside the vendored third-party `QXlsx` library,
unrelated to this app). Keep it that way: if something looks like it needs
`if (Qt.platform.os === "windows")`, look harder for a Qt API that already abstracts
the difference — Qt Quick's device-independent coordinate system, `QQuickStyle`, and
`Loader`-based deferred construction (see below) have covered every real difference
found in this pass without a single platform conditional.

## HiDPI stance: device-independent coordinates only, no manual scaling

The app was already following this correctly by omission before this pass — a
whole-repo grep found **zero** manual `* devicePixelRatio`/`* scale` multiplications
of widths, heights, margins, or font sizes anywhere. **Keep it that way.** Qt Quick
already handles HiDPI scaling (including Windows' per-monitor DPI awareness and
125–200% scale factors) as long as sizes are expressed in ordinary QML units
(`width`, `height`, `anchors.margins`, `font.pixelSize`) rather than being
pre-multiplied by a manually-read scale factor — doing the latter causes *double*
scaling on platforms where Qt already scales the ordinary units for you. The one
place this pass found actual DPI-sensitivity was **not** a missing-scale-factor bug,
it was a genuinely non-scalable asset (see Checkbox below) — that's the pattern to
watch for: a raster image or a `scale:` transform on top of one, not "forgot to
multiply by DPI."

## Font strategy: `pixelSize` everywhere, `pointSize` nowhere

Every `font.*Size` in `src/ui/qml/` now uses `font.pixelSize` — the `font.pointSize`
uses this pass converted (`DisplayField.qml`, `LcdSign1.qml`/`LcdSign2.qml`,
`DevicePage.qml`, `DisplayScreen.qml`, `MainPage.qml`, converted at a 1pt≈1.33px
96dpi ratio to preserve the prior apparent size) are gone. Reason: `pointSize` scales
with the OS's own logical-DPI/text-scaling setting *in addition to* Qt's HiDPI
scaling, while `pixelSize` only scales with Qt's HiDPI scaling — mixing the two within
one app means some text would silently grow differently than the rest of the UI under
Windows' separate text-scaling option. Use `font.pixelSize` for all new text, always,
even for "just this one label."

The one custom font, `Segment7-4Gml.otf` (a pseudo-7-segment digit font used only by
`LcdLabel.qml`, the device-LCD-mimic display), is loaded via `FontLoader` and
referenced through `fontLoader.name` (not a hardcoded family string) — this already
degrades gracefully to the system default font if the load ever fails on either
platform, no fix needed. `Technology.ttf` was bundled into `qrc` but never referenced
anywhere in QML or C++ — removed as dead weight.

## Controls style: explicit `Basic`, set once

`src/core/main.cpp` now calls `QQuickStyle::setStyle("Basic")` before constructing
`QQmlApplicationEngine`. Previously the app never set a style at all, so Qt Quick
Controls resolved whatever the platform default happened to be (confirmed Fusion on
this Linux dev machine; Windows would resolve something else — possibly a different
default per Qt 6.11 build). `Basic` is the one style Qt guarantees is available and
renders identically everywhere with no native OS theming pulled in — this is the
actual, permanent fix for "controls must look the same on Windows and Linux," not a
one-off visual tweak. **Do not remove this call or switch to a native-feeling style**
("Windows", "FluentWinUI3", "macOS") without re-auditing every custom `indicator:`/
`background:`/`contentItem:` override in the codebase — they were built assuming
`Basic`'s baseline behavior.

Needed a new CMake component for this: `QuickControls2` was added to the root
`find_package(Qt6 ...)` call and linked (`Qt6::QuickControls2`) into both the `core`
static library and the `fs_service` executable target directly — the executable
target compiles `src/core/main.cpp` a second time itself (an existing quirk of this
project's `CMakeLists.txt`, not something this pass changed), so the include path had
to be available to both compiles.

## `AppTheme.qml` — the design-token singleton

`pragma Singleton`, auto-visible to every file in the `fs_service.UI` module (no
import needed). Central source for colors, radius, spacing, typography scale, and
animation durations. Before this pass, ~17 files bypassed it with 49 hardcoded hex
color literals — cut down to the 5 deliberately-excluded LCD-mimic widgets (see
below); every other file now references `AppTheme.*`. When adding a new color:
- **Reuse an existing token if the literal already closely matches one** (e.g. exact
  `#ffffff` → `surface`, a near-identical pale blue → `accentSoft`).
- **Add a new, precisely-named token preserving the exact prior value** if it
  doesn't — this pass added `textDisabled`, `textPlaceholder`, `textOnAccent`,
  `mutedGray`, `successFlash`, `tableRowBefore`/`tableRowAfter`/`tableRowAtNorm`,
  `iconHoverTint`, `sidebarBackground`, `wizardPanelAccent`. Preserving the exact
  value (rather than guessing a "close enough" existing token) avoids silently
  changing an appearance nobody asked to change, in an environment where visual
  changes can't be screenshotted/verified against real Windows hardware.
- **Never reintroduce a literal hex color** in a page/component file — if a genuinely
  new color is needed, it belongs in `AppTheme.qml` first.

## `AppCheckBox.qml` — the reusable checkbox pattern

New component, `src/ui/qml/AppCheckBox.qml`, extending `CheckBox` with a fully
custom, vector-drawn `indicator:` (a plain `Rectangle` box + a `Canvas`-drawn
checkmark stroke) instead of the platform style's default indicator. See "Why the
checkbox was pixelated" below for the root cause this replaces.
`LabeledCheckbox.qml` (the app's pre-existing label+checkbox row component, used 10×
across `ChartsPage.qml`/`DaemonReportSettingsForm.qml`) now instantiates
`AppCheckBox` instead of a bare `CheckBox` internally — its own public API
(`labelText`/`checked`/`labelWidth`/`fontSize`/`active()`) is unchanged, so no call
site needed to change. The `checkboxScale` property this used to expose (and that
three call sites in `DaemonReportSettingsForm.qml` set to `1.5`) was removed
entirely, along with those three usages — it was an item-level texture-space scale
transform, the actual mechanism causing the pixelation this component now fixes by
construction (real `indicatorSize`, no scale hack).

If a future component needs a checkbox, use `AppCheckBox` directly (it works standalone
too, not just through `LabeledCheckbox`) rather than a bare `CheckBox` — that's the
whole point of extracting it.

### Why the checkbox was pixelated

`LabeledCheckbox.qml` used to wrap a completely unstyled native `CheckBox` with no
custom `indicator:`, plus `scale: 1.5` as an item-level transform. With no
`QQuickStyle` set (see above), the checkbox's actual visual style was whatever Qt
resolved as the platform default — and both the `Fusion` and `Basic` styles bundled
with Qt 6.11 draw their checkmark *glyph* via a small raster PNG (the box outline
itself is vector in both). Rasterizing at native size, then stretching 1.5× via a
texture-space `scale` transform, doubles down on any resolution shortfall — and on
Windows, the OS's own additional DPI scaling (125–200%) stacks on top of that already-
doubled transform. `AppCheckBox` fixes this at the source: real pixel dimensions
(`indicatorSize: 20`, no `scale`), and a `Canvas`-drawn checkmark, which Qt Quick
re-rasterizes at the actual output resolution on every repaint (the same pattern
`SevenSegmentDisplay.qml` already used elsewhere in this app) — so it stays crisp at
any DPI without a static asset of any resolution being involved at all.

## Explicitly out of scope / not touched this pass

- **Full visual rewrite of all ~40 pages.** This pass fixed the diagnosed root causes
  (chart, checkbox) and consolidated the theme/font inconsistencies the audit
  actually found. It did not rewrite pages/components the audit didn't implicate in
  a concrete bug.
- **`SevenSegmentDisplay.qml`, `LcdLabel.qml`, `LcdSign1.qml`/`LcdSign2.qml`,
  `DisplayScreen.qml`'s own hardcoded colors** (their font-unit fixes were made —
  see above — but their *colors* were deliberately left alone). These are bespoke
  widgets styled to mimic a physical device LCD panel (e.g. `#97bf86` "backlight
  green") — not part of the general design system, not implicated in either
  diagnosed bug, and changing their colors risks a stylistic regression nobody asked
  for. If asked to theme these too in the future, treat it as its own deliberate
  request, not a mechanical AppTheme sweep.
- **Windows packaging/`windeployqt`.** No packaging scripts exist in this repo at
  all — nothing to audit or fix, and this environment cannot produce or test a
  Windows build. For a future Windows package: run `windeployqt` on the built
  executable, and separately verify it captures the WebEngine-specific deployment
  needs (`QtWebEngineProcess.exe`, `resources/` — `icudtl.dat`, `qtwebengine_*.pak` —
  and `translations/qtwebengine_locales/`), which `windeployqt` handles automatically
  when given `--webengine`, but this has not been exercised or verified anywhere in
  this codebase.

## Verification performed vs. not possible in this environment

Every change above was verified via `cmake --build .` (clean) and a
`QT_QPA_PLATFORM=offscreen` smoke run (zero new QML/JS warnings) after each stage,
on Linux, in this environment — there is no Windows machine available here.
**Nothing in this document is Windows-verified.** The chart fix and the checkbox fix
are both evidence-backed reasoning from Qt/Chromium's documented behavior plus static
analysis of this specific codebase, not observed-and-fixed Windows bugs. Test matrix
status (Windows 10/11 × 100/125/150/175/200%, monitor-DPI-transition, resize/maximize)
is entirely unexercised here — see `task-state.md` for the explicit list of what
still needs a human with access to Windows hardware to confirm.
