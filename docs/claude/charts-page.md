# ChartsPage — time-range slider investigation

Scope: `src/ui/qml/ChartsPage.qml`, `src/ui/qml/CustomRangeSlider.qml`,
`src/ui/charts/scripts/temp_chart.js`, `src/services/reports/databridge.h/.cpp`,
`src/services/storage/unifiedinfostorage.h/.cpp`, `ApplicationContext::initConnections()`.

## Structure

- `ChartsPage.qml`: `timeRange` (`CustomRangeSlider`, dual-handle, `fromValue`/`toValue` in
  `[0,1]`) at the top, bound `fromValue: currentFromValue` / `toValue: currentToValue`
  (two QML properties on `root`). `onRangeChanged: updateDelay.restart()` — a 200ms
  `Timer` that on trigger did `currentFromValue = timeRange.fromValue; currentToValue =
  timeRange.toValue; DeviceInfo.setLogDataRange(timeRange.fromValue, timeRange.toValue)`.
  A `Label timePeriodDisplay` below the slider shows `DeviceInfo.logCutStartTime + " - "
  + DeviceInfo.logCutEndTime` (server-confirmed applied range, **not** a live preview).
  `chartArea` hosts a `WebEngineView` (`charts/page.html`) fed via `QWebChannel`.
  `dataBridgeWrapper` (a QML `QtObject`, registered on the channel as `"dataBridge"`)
  forwards the real C++ `DataBridge`'s signals (`appContext.dataBridge.dataUpdated.connect
  (dataBridgeWrapper.dataUpdated)`, same for `controlRangesUpdated`/`saveChartRequested`).

- **C++ chain (verified correct, end to end):**
  `UnifiedInfoStorage::setLogDataRange(from, to)` (Q_INVOKABLE, `from`/`to` are `[0,1]`
  fractions of the full log span) → stores `m_logDataStart/End` → `updateFilteredLogs()`
  → filters `m_logs` into `m_logsCut` → `emit logsDataChanged(m_logsCut)` (also emits
  `logsStartTimeChanged`/`logsEndTimeChanged`, which drive `logCutStartTime`/
  `logCutEndTime`). `ApplicationContext::initConnections()` wires
  `UnifiedInfoStorage::logsDataChanged → DataBridge::onLogDataReady` — confirmed present
  (`applicationcontext.cpp:205-206`). `DataBridge::onLogDataReady` rebuilds
  `m_lastChartData` and `emit dataUpdated(...)`. So a slider-driven `setLogDataRange` call
  **does** reach `DataBridge::dataUpdated` correctly today.

- **JS side (`temp_chart.js`, verified correct):** `initWebChannel()` connects
  `dataBridgeGlobal.dataUpdated.connect(...)`; the handler calls `createChart()` on first
  data, `updateChart(data)` on subsequent emissions — `updateChart` does update
  `chart.data.labels`/datasets and calls `chart.update()`. No bug found here either.

## Root cause: the slider itself loses external sync after the first drag

`CustomRangeSlider.qml`'s handles used a **plain declarative binding** for position:
```qml
x: root.fromValue * (root.width - width)
...
onXChanged: { if (leftDrag.active) root.fromValue = x / (root.width - width) }
```
`DragHandler` (through its default `target: parent`) **imperatively** sets `leftHandle.x`
while dragging. In QML, any imperative write to a property — including one made by an
Input Handler manipulating its target — **permanently severs that property's declarative
binding**. So after the *first* drag, `leftHandle.x`'s binding to `root.fromValue * (...)`
is gone forever; from then on `x` is driven solely by the drag handler + the
`onXChanged` write-back to `root.fromValue`.

Consequence: dragging still visually "worked" in the sense that the handle *could* still
be moved by hand (DragHandler doesn't need the binding), and `root.fromValue` still got
updated → `rangeChanged()` still fired → the debounce timer still called
`setLogDataRange()`, whose C++ chain is intact (see above) — **so the chart data itself
was never actually broken**. What broke was **external → visual sync**: once a handle had
been dragged once, any code that later set `timeRange.fromValue`/`toValue` from *outside*
the component (`Connections { target: DeviceInfo; onLogsTimePeriodChanged: ... }`, fired
whenever new log data loads and the range is expected to reset to the full `[0,1]` span)
could no longer move the handle — the value changed, but the visual position stayed
wherever the last drag left it. This reads to the user as "I moved the slider, the chart
stopped tracking it" / "the selection is broken", because after any interaction, the
handle position and the actual applied range silently diverge from that point on. It is
also the same reason `ChartsPage.qml` needed a second, separate `currentFromValue`/
`currentToValue` "mirror" property in the first place — working around a component that
can't reliably keep its own external binding alive, i.e. **duplicated state to compensate
for a real bug**, both against the instructions and confusing to reason about (its value
only actually updates *after* the debounce fires today, further away from "live").

## Fix plan

1. **`CustomRangeSlider.qml`**: replace the plain `x: ...` binding on each handle with an
   explicit `Binding { target: <handle>; property: "x"; value: root.fromValue * (...);
   when: !xDrag.active }`. A `Binding` element re-establishes itself every time `when`
   becomes true again — unlike a plain property binding, it survives being overridden by
   the drag handler. This makes the component correctly reflect *any* external
   `fromValue`/`toValue` change at any time, while still allowing free dragging (the
   binding is simply suspended, via `when`, for the duration of an active drag). No
   external API change — `fromValue`/`toValue`/`minRange`/`rangeChanged()` unchanged.
2. **`ChartsPage.qml`**: remove the now-unnecessary `currentFromValue`/`currentToValue`
   mirror properties (dead weight now that the component correctly holds its own state
   and can be set directly: `timeRange.fromValue = 0` in the reset `Connections` handler
   is enough). Bind a new live label directly to `timeRange.fromValue`/`timeRange.toValue`
   (which already update every drag frame via the existing `onXChanged` write-back — no
   new plumbing needed for "live"). Keep `DeviceInfo.setLogDataRange(...)` debounced
   behind a `Timer` (renamed interval 200ms → 300ms per spec, `restart()` already gives
   correct "reset on every movement" debounce semantics — this part was not broken).
3. **Live time label**: needs to turn a `[0,1]` fraction into an absolute date/time
   *without* waiting for the debounced C++ round-trip (`logCutStartTime`/`logCutEndTime`
   only update *after* `setLogDataRange` runs). `UnifiedInfoStorage` already computes
   exactly this interpolation server-side (`getLogCutStartTimeString()`:
   `m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataStart`) but only exposes
   it as a pre-formatted **string**, and only for the *applied* (debounced) range — not
   usable for a live per-frame label. `getLogsStartTime()`/`getLogsEndTime()` (raw epoch
   `long`, the **full, un-cut** span) already exist in `UnifiedInfoStorage` but are plain
   C++ methods, not `Q_INVOKABLE` — added that macro (purely additive, zero behavior
   change to existing C++ callers) so QML can do the same well-known interpolation
   formula client-side for a live preview: `epoch = start + (end-start)*fraction`, then
   `Qt.formatDateTime(...)`. This does not duplicate business logic (same trivial linear
   interpolation, only the display formatting differs — chosen `dd.MM.yyyy HH:mm`,
   matching the format already used elsewhere in the app, e.g. `MainPage.qml`'s
   `timeDisplay`), and does not replace the existing debounced `logCutStartTime`/
   `logCutEndTime` label (kept as-is below the slider — now reads as "currently applied
   range", complementing the new "live preview while dragging" label above the slider).

No C++ business logic changed beyond exposing two already-existing getters to QML.
