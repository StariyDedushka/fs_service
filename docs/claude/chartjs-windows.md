# Chart.js not rendering on Windows 11 — diagnosis and fix

Reported symptom: the interactive Chart.js chart in `ChartsPage.qml`'s "Журналы и
графики" tab does not visually appear on Windows 11, while the *same* chart
machinery (same HTML/JS, same `page.html`) correctly produces images for the PDF
report via `ChartExportView.qml`'s hidden `WebEngineView`. This doc records the
diagnosis and the fix. **No Windows machine was available to verify this against —
the diagnosis is static analysis + reasoning from Qt/Chromium's documented behavior,
not an observed-and-reproduced Windows bug.** Confirm on real Windows hardware before
treating this as closed.

## Two pipelines, side by side (before the fix)

```
Interactive (broken on Windows 11)          Export (always worked)
─────────────────────────────────           ─────────────────────────────────
Main.qml's StackLayout                      Main.qml's root Window (direct child)
  └─ ChartsPage (index 1, not index 0)         └─ ChartExportView (always visible)
       └─ chartArea/webView                         └─ exportWebView
            constructed eagerly,                        constructed eagerly,
            StackLayout sets                            visible: true from
            visible: false                              construction (only
            (MainPage is index 0)                        ever off-screen via x/y)
            │                                            │
            anonymous WebEngineProfile                   no profile: property
            (no storageName →                            → WebEngineProfile
            off-the-record, its own                      .defaultProfile()
            Chromium BrowserContext)                      (shared, persistent)
```

Both load the identical `qrc:/charts/page.html` / `temp_chart.js` / `chart-datasets.js`
— same Chart.js version, same canvas-sizing `waitForSize` polling idiom (confirmed by
re-reading `temp_chart.js`: the interactive path's `createChart()` and the export
path's `renderExportChart()` use the *identical* up-to-20×100ms
`canvas.getBoundingClientRect()` polling loop before ever constructing the `Chart.js`
instance — this ruled out "only export waits for layout" as the explanation).

## Root cause

`ChartsPage`'s `WebEngineView` was a **statically, eagerly declared child of a
`StackLayout`** at index 1 (`MainPage` is index 0 and loads first). `StackLayout`
gives every non-current child `visible: false` intrinsically — so the WebEngineView's
underlying Chromium compositor surface was constructed while `visible: false`, and
stayed that way until the user first clicked the "Журналы и графики" tab (itself
gated behind `mainPage.dataReceived`, so guaranteed to be some time after startup).

A `QQuickWebEngineView` compositor surface initialized while hidden can fail to ever
properly attach on some Qt/RHI/platform combinations — this is a known category of
QtWebEngine bug, and platform-asymmetric because Windows' default Qt Quick RHI
backend (Direct3D11) has historically had more of these compositor-attach edge cases
than Linux's default (OpenGL) — this app sets no RHI override anywhere (confirmed by
grep), so each platform runs its own Qt-chosen default. `ChartExportView`'s
`exportWebView`, by contrast, is a direct child of the root `Window`, `visible: true`
from construction, only ever off-screen-positioned — it never enters the "constructed
hidden" state, which is exactly why chart image capture for the PDF worked while the
on-screen chart didn't: **both use the same JS, the difference was purely in how the
embedding `WebEngineView` reached the screen.**

A secondary, compounding difference: `webView` used an inline anonymous
`WebEngineProfile` with no `storageName` (→ Qt WebEngine treats this as
off-the-record, its own separate Chromium `BrowserContext`), while `exportWebView`
had no `profile:` property at all (→ falls through to the shared, persistent
`WebEngineProfile.defaultProfile()`). Two different browser contexts backing
visually identical content, for no functional reason — the `onDownloadRequested`
handler on `webView`'s profile turned out to be dead code from an earlier,
since-superseded "print via browser download" approach (actual PDF export goes
through `ChartExportBridge`/`PdfExporter`, built earlier this session, not a browser
download at all).

## The fix

**1. Defer `WebEngineView` construction until the tab has actually been shown once.**
`ChartsPage.qml` gained:
```qml
property bool isActiveTab: false        // set by Main.qml
property bool chartSurfaceReady: false  // latches true, never resets
onIsActiveTabChanged: if (isActiveTab) chartSurfaceReady = true
Component.onCompleted: if (isActiveTab) chartSurfaceReady = true
```
`Main.qml` binds `chartsPage.isActiveTab: stack.currentIndex === 1`. The
`WebEngineView` (plus its `WebChannel`/bridge `QtObject`) now lives inside a
`Loader { active: root.chartSurfaceReady; sourceComponent: chartSurfaceComponent }`
— so it's only *constructed* the first time the tab becomes current, never while
`StackLayout` has it hidden. Once constructed, `StackLayout` toggling `visible` on
subsequent tab switches is fine — the pathological case is specifically
*construction* while hidden, not later visibility toggling.

Because the `dataBridgeWrapper` `QtObject` moved inside the `Loader`'s `Component`,
its id is no longer in `ChartsPage.qml`'s flat file-level id namespace (`Component`
creates its own scope). The one external reference
(`variableToggleRow.pushVisibility()`, used by the per-variable chart toggle
checkboxes) now reaches it via `chartLoader.item.dataBridgeWrapper`, exposed through
a self-referential `property alias dataBridgeWrapper: dataBridgeWrapper` on the
loaded component's root `Item`.

**2. Drop the anonymous off-the-record profile.** `webView` no longer declares a
`profile:` at all, so it now shares the same default profile `exportWebView` already
used successfully.

## Lifecycle, restated

```
pageLoaded  →  Loader becomes active (first tab visit)  →  WebEngineView constructed
    →  page.html loads  →  temp_chart.js's initWebChannel() detects channel.objects.dataBridge
    →  dataBridgeGlobal.getChartData() / dataUpdated  →  createChart()
    →  waitForSize polling (≤20×100ms)  →  new Chart(...)  →  visible chart
```
No new `Timer { interval: 1000 }`-style blind delay was added anywhere — the existing
`waitForSize` polling (already present, already identical between both pipelines) is
the real readiness gate; the fix was making sure the surface it's polling actually has
something to report in the first place.

## What changed vs. what's untouched

- Changed: `ChartsPage.qml` (Loader wrapping, `isActiveTab`/`chartSurfaceReady`,
  `pushVisibility()`'s bridge lookup, profile removal), `Main.qml`
  (`isActiveTab` binding).
- Untouched: `temp_chart.js`, `chart-datasets.js`, `page.html`, `ChartExportView.qml`,
  `ChartExportBridge`, `DataBridge`, the whole PDF report pipeline — none of this
  needed to change; the export path was already the working reference.
- Chart requirements reconfirmed still intact post-fix (unaffected by this change,
  since no chart-rendering logic moved): single-variable / combined display modes,
  temperature range −40..+70°C, humidity range 0..100%, PDF screenshots for both.

## Verification

`cmake --build .` clean, `QT_QPA_PLATFORM=offscreen` smoke run shows the export
view's WebChannel initializing at startup ("Chart export mode active") while the
interactive view's WebChannel now does **not** initialize until the tab is switched
to — confirmed via log output, matching the intended deferred-construction behavior.
Not verified: that the chart actually paints correctly on Windows 11 after this fix —
only a person with Windows access can confirm the symptom is actually gone.
