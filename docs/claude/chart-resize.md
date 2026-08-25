# Interactive chart not scaling correctly on window resize

Reported symptom: the interactive Chart.js chart in `ChartsPage.qml`'s "Журналы и
графики" tab only renders correctly at the window's initial size or when maximized
to fullscreen — resizing to anything in between looks wrong.

## Root cause: two independent, uncoordinated resize mechanisms

`src/ui/charts/scripts/temp_chart.js` already has its own manual canvas-sizing
pipeline, needed because Chart.js's own internal resize listener isn't reliable
inside a QtWebEngine-embedded view (same category of surface quirk documented in
`docs/claude/chartjs-windows.md`):

```js
const observer = new ResizeObserver(() => { updateCanvasSize(); });
observer.observe(document.getElementById('myChart'));
```

`updateCanvasSize()` reads `canvas.getBoundingClientRect()` (the canvas's actual
CSS-rendered box — pinned to fill its container by `page.html`'s
`#myChart { width: 100% !important; height: 100% !important; }`) and writes it
straight into `canvas.width`/`canvas.height` (the drawing-buffer attributes), then
calls `chart.resize()`.

But `createChart()`'s Chart.js options also had `responsive: true,
maintainAspectRatio: true` — which makes Chart.js install a **second**, independent
resize path of its own: an internal listener that computes its *own* idea of the
correct canvas size, locked to a fixed aspect ratio (Chart.js's default is `2`,
i.e. 2:1) derived from the container's width, and writes that into the canvas
itself. `!important` in `page.html`'s stylesheet neutralizes Chart.js's attempt to
set the CSS-visible box size via inline styles, but its aspect-locked *drawing
buffer* calculation still happens and still competes with the page's own
`updateCanvasSize()` for control of the same canvas.

Two uncoordinated `ResizeObserver`-driven paths writing to the same canvas, with no
guaranteed ordering between them, means whichever one runs last for a given resize
"wins" — which is exactly why some sizes looked fine (the aspect-locked value
happened to coincide closely with the true container box) and others didn't
(they diverged, and the buffer ended up mismatched from the CSS box, so the browser
stretched the rasterized chart to fill it).

`renderExportChart()` (the one-shot chart render used for the PDF report, via the
always-visible `ChartExportView.qml`) never had this bug — it already uses
`responsive: false` with fully manual sizing, letting the page's own
`waitForSize()`/canvas-attribute logic be the single source of truth.

## Fix

`createChart()`'s Chart.js options (`src/ui/charts/scripts/temp_chart.js`):
`responsive: true, maintainAspectRatio: true` → `responsive: false,
maintainAspectRatio: false` — matches `renderExportChart()`'s already-proven
pattern exactly. Chart.js no longer installs its own competing resize/aspect-ratio
logic; the existing `ResizeObserver` + `updateCanvasSize()` + manual `chart.resize()`
call remains the single owner of canvas sizing, same as it already correctly is for
the export path.

No changes needed to `updateCanvasSize()`, the `ResizeObserver` wiring, `page.html`'s
CSS, or any QML layout code — the outer QML geometry (`ChartsPage.qml`'s
`chartArea`/`chartLoader`, both reactively anchored to the window's actual size) was
already correct; the bug was entirely inside the two-resize-mechanisms conflict in
this one JS options block.

## Follow-up: chart went blank on resize instead of stretching

After the `responsive`/`maintainAspectRatio` fix above, the chart started
disappearing on resize instead — reappearing "by chance" or when a variable
visibility checkbox was toggled. Root cause: `updateCanvasSize()`'s
`canvas.width = rect.width; canvas.height = rect.height;` clears the canvas's
raster **immediately and synchronously** (a documented HTML canvas behavior — any
write to `width`/`height` resets the bitmap). The redraw that's supposed to follow,
`chart.resize()`, routes through Chart.js's own animation system
(`animation: { duration: 300 }` is set in `createChart()`'s options), which
schedules its actual paint via `requestAnimationFrame` rather than painting
synchronously. If a second `ResizeObserver` tick lands within that 300ms window —
routine during an interactive window drag, which fires many resize events per
second — it clears the canvas again before the first animated redraw ever
finishes, and the chart never gets a completed frame. The checkbox-toggle path
(`setVisibleVariables()`) never had this problem because it calls
`chart.update({ duration: 0 })` — synchronous, no animation window to be
interrupted in.

**Fix**: `updateCanvasSize()` now calls `chart.update({ duration: 0 })` right
after `chart.resize()`, so every resize gets the same guaranteed-synchronous
repaint the checkbox path already relied on, instead of trusting `resize()`'s own
animated (and here, unreliable) redraw.

## Follow-up 2: two resizes needed before the chart caught up

After both fixes above, resizing the window once left the chart at its old size —
a second resize was needed to make it catch up. `updateCanvasSize()` was being
called directly, synchronously, on every single `ResizeObserver` tick, and a
continuous window drag fires many of those in quick succession. Reading
`canvas.getBoundingClientRect()` immediately on a given tick can catch the
WebEngineView's viewport mid-reflow rather than at its true final size — so the
last tick of the first drag could measure a stale, intermediate size; only the
second drag's ticks then observed the (by-then-actually-settled) first drag's
real final layout.

**Fix**: debounce the `ResizeObserver` callback — a new `scheduleCanvasResize()`
clears/restarts a 200ms `setTimeout` on every tick and only calls
`updateCanvasSize()` once no further resize event has arrived within that window,
matching the same debounce idiom `ChartsPage.qml`'s time-range slider already uses
(`rangeUpdateTimer`, 300ms). Giving layout a quiet period before measuring means
the single post-debounce read reflects the drag's real final size, not a
mid-drag snapshot. `scheduleSave()`'s own direct call to `updateCanvasSize()`
(triggered by new data arriving, not by dragging) was left untouched — different
call site, different purpose, no debounce needed there.

## Verification

Confirmed via code reading (Chart.js's documented `responsive`/`maintainAspectRatio`
semantics, the animation-system/`requestAnimationFrame` timing argument above, and
re-confirming `renderExportChart()`'s already-working sibling options) rather than
a live resize test — this environment has a real X display but no
window-automation tooling (`xdotool`/`wmctrl`) available to drive a programmatic
resize sequence, and `ChartsPage`'s interactive chart only ever constructs once a
device/SD data source has actually populated `LogRepository` (the
`chartSurfaceReady` gate), so an unattended offscreen smoke run doesn't exercise
it either. Rebuild clean, `ctest` 2/2 still passing both times (unaffected — this
is a JS-only change embedded via `qrc`, no C++/QML touched). **Ask the user to
confirm both fixes visually** by dragging the window to a few intermediate sizes
with real chart data loaded.
