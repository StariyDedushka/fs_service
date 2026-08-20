# Chart export pipeline — PDF chart images

How the 102/212 PDF report's two chart images (fixed-range temperature, fixed-range
humidity) get produced, and how the interactive `ChartsPage.qml` chart's new
per-variable toggles work. See `reports.md` for how these images reach the PDF itself.

## Why a second `WebEngineView` instead of reusing ChartsPage's

Hard constraint from the task spec: **PDF generation must not depend on UI** —
`ExportManager::generatePdf()` can be called from a daemon/headless context
(`ApplicationContext::initDaemonAutoDownload()`), and even when there is a UI, the
report's chart images must not depend on `ChartsPage.qml`'s current on-screen state
(what the user has scrolled to, what range they've selected interactively, etc.).

The fix is a second, hidden `WebEngineView` instance (`ChartExportView.qml`,
instantiated once in `Main.qml`, a real second top-level `Window` kept invisible via
`opacity: 0` + off-screen position rather than `visible: false` — QtWebEngine can skip
renderer initialization for items that are never actually composited, so the safer bet
is a genuinely-rendered-but-invisible window). It loads the **same**
`qrc:/charts/page.html` / `temp_chart.js` / `chart-datasets.js` the interactive chart
uses — reusing the existing chart engine, not building a second one — just through an
independent `QWebChannel` with its own bridge object (`ChartExportBridge`, sibling to
`DataBridge`, not a replacement).

## Dual-mode `temp_chart.js`

`page.html` doesn't know which mode it's in until `initWebChannel()`'s callback fires
and inspects which object the channel registered:
```js
new QWebChannel(qt.webChannelTransport, function(channel) {
    if (channel.objects.chartExportBridge) {
        initExportMode(channel.objects.chartExportBridge);
        return;
    }
    dataBridgeGlobal = channel.objects.dataBridge;
    // ... existing interactive wiring, unchanged ...
});
```
- **Interactive mode** (`ChartsPage.qml`): unchanged existing behavior — combined
  chart, computed (not fixed) axis ranges, debounced auto-save to `chart.png` via
  `saveChart()`. Now also listens for a `visibleVariablesChanged` signal (see below).
- **Export mode** (`ChartExportView.qml`): `initExportMode()` connects
  `bridge.renderRequested` to `renderExportChart(variable, labels, values, rangeMin,
  rangeMax)`, which destroys any existing chart on the shared `#myChart` canvas and
  builds a fresh **single-series** Chart.js chart with **fixed, non-computed** axis
  bounds (animation disabled for deterministic capture), then calls
  `captureForExport(variable)` — same `html2canvas` capture technique as the
  interactive view's `saveChart()`, but delivering through
  `exportBridgeGlobal.deliverImage(variable, base64Png)` instead of
  `dataBridgeGlobal.saveChartImage(...)`. Colors are fixed red (temperature) / blue
  (humidity), matching the sample report — distinct from the interactive chart's
  teal/blue palette, since this is a single-purpose rendering, not the live chart.

## C++ orchestration (`ExportManager::generatePdf()`)

Chart capture only runs for the shared 102/212 standard report (`m_activePdfId ==
"102"` or `"212"`) — Si3k keeps its own separate, unmodified `chart.png` pipeline.

```
ExportManager::generatePdf()
  ├─ buildChartSeries()               // labels + temp/humidity values from
  │                                   // IExportDataProvider::getLogData(),
  │                                   // respecting getIsExternalSensor()
  ├─ captureChartImage("temperature", ..., -40, 70)
  ├─ captureChartImage("humidity", ..., 0, 100)
  ├─ activePdf->setChartImages(tempImage, humidityImage)
  └─ activePdf->createPdf()
```

`captureChartImage()` calls `ChartExportBridge::requestChart(...)` (a same-thread,
direct call — `ChartExportBridge` lives on the main thread, no queuing needed) and
blocks with a local `QEventLoop` until `ChartExportBridge::imageReady(variable, image)`
fires for that variable, or a 10s safety timeout elapses (the hidden view's WebEngine
process could in principle fail to load/respond). This is a new idiom for this
codebase — no prior `QEventLoop`-quit-on-signal usage existed — chosen because the
WebChannel round-trip to the Chromium renderer process is inherently async on the main
thread, so the established `QMetaObject::invokeMethod(..., Qt::BlockingQueuedConnection)`
cross-thread pattern used elsewhere in this app doesn't apply here (that pattern needs
a genuinely separate `QThread` on the other end; `ChartExportBridge` isn't one).

This replaces the previous passive/racy mechanism: `temp_chart.js` used to auto-save a
combined chart to `chart.png` on a debounce timer, and `PdfExporter212`/`Si3k` just
hoped that file was current by the time the user clicked "Сгенерировать" — no
synchronization existed. 102/212 now actively request and wait for a fresh render;
Si3k's `chart.png` path is untouched (out of scope, its report is confirmed correct
as-is).

## Interactive chart per-variable toggles (unrelated to the PDF pipeline)

`Data::LogPoint` already carries `tempCIn`/`tempCOut`/`humidityIn`/`humidityOut` —
`DataBridge::buildChartData()` used to forward only the internal (`*In`) pair;
external values were decoded but silently discarded before reaching the chart. No
dew point/pressure concept exists anywhere in the data model (confirmed by grep), so
the four series here are the complete set the app actually supports.

- `DataBridge::buildChartData()`/`updateValueRanges()` now also forward
  `temperatureOut`/`humidityOut` arrays and fold them into the axis-range computation
  (so toggling an external series on never gets clipped by a range sized for internal
  only).
- `chart-datasets.js` gained `getTemperatureOutDatasetConfig()`/
  `getHumidityOutDatasetConfig()` — same axes as their internal counterparts
  (`temperatureOut` stays on `y`, `humidityOut` stays on `yRight`), so toggling them
  never mixes temperature and humidity ranges onto one axis.
- `temp_chart.js` gained `setVisibleVariables(vars)`, driven by a **QML-local** signal
  (`dataBridgeWrapper.visibleVariablesChanged` in `ChartsPage.qml` — pure UI state,
  not backed by any C++ signal, so no `Component.onCompleted` relay is needed for this
  one, unlike `dataUpdated`/`controlRangesUpdated`/`saveChartRequested`). Four new
  `LabeledCheckbox` toggles above `chartArea` in `ChartsPage.qml` (Т/Вл ×
  внутр./внешн.) call this on change; internal series default on, external default
  off, matching the chart's pre-existing look until a user opts in.

This chart is explicitly allowed to look different from the two specialized PDF
charts and is never touched by the export pipeline above.
