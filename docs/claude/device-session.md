# Device session — connection state vs. data state

## Two separate concepts, two separate backend properties

- **`DeviceStatus.connected`** — a device is present and identified. Set by
  `onDeviceFound()`, reset by `resetDeviceStatus()` (wired to
  `SerialProtocolDispatcher::disconnected`/`failedToConnect`).
- **`DeviceStatus.dataReady`** — the log/measurement data Journals & Charts need has
  actually been freshly received *in the current connection session*. Set by
  `onLogsReadFinished()` (wired to `SerialProtocolDispatcher::logsReadFinished`),
  reset alongside every other field in `resetDeviceStatus()`.

`connected == true` does **not** imply `dataReady == true` — a device can be found
and identified long before its logs have actually been downloaded. Nothing in this
codebase should ever gate Journals/Charts on `connected` alone.

## Why the tab used to stay disabled after reconnect

Not a QML bug — `MainPage.qml`'s own reset logic (`dataReceived` reset on
`disconnected`/`failedToConnect`, left false on `deviceFound`) was already correct.
The real cause was a cross-thread race in `SerialProtocolDispatcher::downloadData()`:
it read `m_manager->isConnected()` directly from the main thread with no
synchronization, while `m_manager` (`SerialManager`) lives on the worker thread. A
stale read right after a reconnect silently routed `downloadData()` into
`connectToDevice()` instead of `updateAllData()` — no error, no signal,
`logsReadFinished()` never fired, so the data-ready state never flipped back on.

Fixed by adding a plain `bool m_connected` member to `SerialProtocolDispatcher`
itself, kept in sync purely by its own already-queued signal handlers
(`onDeviceFound`/`onDisconnected`/`onFailedToConnect` — all delivered via
`Qt::QueuedConnection` from `SerialManager`, so no cross-thread read needed at all).
`downloadData()` now checks `m_connected` instead of asking the worker thread
directly. (`onDeviceFound()`'s own `m_manager->isConnected()` read, checking whether
the transport is already open before re-opening it, was deliberately left
unchanged — it runs inside a slot invoked via the same queued connection whose
signal was just emitted by the worker thread, which already establishes the
necessary happens-before relationship; it also asks a different question, live
transport state, not session-level "is a device considered connected.")

## Where each page's data-ready state comes from

- **`WizardStepDownload.qml`**: binds `canProceed` directly to `DeviceStatus.dataReady`.
  Used to maintain its own local `dataReceived` property that was never reset on
  disconnect at all — replaced entirely rather than patched, since the shared
  backend property is strictly simpler and already correctly reset.
- **`MainPage.qml`**: `dataReceived` is deliberately broader — it also unlocks after
  a SD-card import (`SDManager.onLogDataReady`), which is architecturally
  independent of any live connection and never fires `logsReadFinished`. So it's a
  derived binding: `property bool dataReceived: DeviceStatus.dataReady ||
  root.sdDataReceived`, with `sdDataReceived` a small page-local flag set only by
  the SD-import handler and reset alongside the existing disconnect handlers.

## `LogRepository` reset on disconnect

`LogRepository` had no `clear()`/reset method at all — old session's log data
persisted indefinitely after a disconnect, only overwritten by the next successful
read. Added `LogRepository::clear()`, wired in `ApplicationContext::initConnections()`
to the same `SerialProtocolDispatcher::disconnected`/`failedToConnect` signals
`DeviceStatus::resetDeviceStatus()` already listens to. Emits every signal the class
declares, including `logsTimePeriodChanged` (easy to miss — `ChartsPage.qml`'s range
slider and date-range label are driven exclusively by that one signal; omitting it
would leave them frozen on stale values even after the underlying data was cleared).

## Duplicate-connection audit

One real instance found and fixed: `SerialManager::setupPollTimer()` used to
`connect(disconnected, stopPollTimer)` *inside* its own body, which reruns on every
reconnect (the function's `if(m_pollTimer) return` guard doesn't stop this, since
`stopPollTimer()` nulls `m_pollTimer` back out) — each cycle added another duplicate
connection. Moved to the constructor (one-time wiring). No duplicate-connection risk
was found in QML `Connections` blocks anywhere — they're declared once per
persistent component instance, not recreated per tab switch or reconnect.

## Reconnect cycle, end to end

```
disconnect → SerialProtocolDispatcher::disconnected/failedToConnect
    → DeviceStatus::resetDeviceStatus() (connected=false, dataReady=false)
    → LogRepository::clear() (old log data wiped, ChartsPage/MainPage re-render empty)
    → MainPage.qml/WizardStepDownload.qml's dataReceived/canProceed re-derive to false
    → Journals/Charts tab disabled

reconnect → SerialProtocolDispatcher::deviceFound → DeviceStatus::onDeviceFound()
    (connected=true, dataReady still false)
    → tab stays disabled

download → SerialProtocolDispatcher::downloadData() (now race-free)
    → ...→ logsReadFinished → DeviceStatus::onLogsReadFinished() (dataReady=true)
    → tab enabled
```

Repeats indefinitely across any number of connect/disconnect cycles — nothing in
this chain accumulates state or requires a fresh app launch to work again.
