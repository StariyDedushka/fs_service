# Setup Wizard — device discovery flow

## Thread ownership (unchanged by this work, confirmed via `ApplicationContext::initSerialManager()`)

```
Main/UI thread                              m_serialThread (worker)
───────────────                             ───────────────────────
SerialProtocolDispatcher (QML singleton)
DeviceStatus
Si3kTableGateway
        │ QMetaObject::invokeMethod(..., Qt::QueuedConnection)
        ▼
                                             SerialManager
                                             Si3kRangeTableHandler
                                                   │
                                                   ▼
                                             SerialTransport (owns QSerialPort)
```

Every cross-thread call already goes through `QMetaObject::invokeMethod` with
`Qt::QueuedConnection` (or `BlockingQueuedConnection` for `setProtocol()`, deliberately,
to eliminate a race between setting the protocol and the next scan reading it). The UI
thread never touches `QSerialPort` directly. This was correct before the wizard fix and
stays correct after — the wizard bug was not a threading bug.

## Discovery entry point

`WizardStepConnect.qml`'s search button calls `SerialDispatcher.searchWithAllProtocols()`
— the same call `MainPage.qml`'s "Подключиться" button already used successfully. It
does **not** call `connectToDevice()`.

### Why not `connectToDevice()`

`SerialProtocolDispatcher::connectToDevice()` branches on `m_activeProtocol`:
- empty → `searchWithAllProtocols()` (real full port×protocol scan)
- non-empty → `connectWithRecovery()` (narrow single-protocol reconnect via the old
  `SerialManager::autoSearchComPorts()`)

`m_activeProtocol` is set by any prior successful connect in the same run — MainPage,
a previous wizard attempt, or a daemon CLI launch (`ApplicationContext::daemonFoundDevice`).
By the time a user reaches the wizard it is very likely already non-empty, so
`connectToDevice()` silently routes into the narrow reconnect path instead of a real
scan — the root cause of the wizard's "fails almost instantly" symptom.
`connectToDevice()`/`connectWithRecovery()` are not removed: `downloadData()` still
legitimately uses `connectToDevice()` as a not-currently-connected fallback.

## Transport-layer idempotency fix

`SerialTransport::open()` now closes an already-open port before reopening it
(`serialtransport.cpp`). Previously, nothing guarded against `openNamed()`/`open()`
being called while the port was already open from a prior session — reopening an
already-open `QSerialPort` fails or misbehaves per-platform, compounding the wizard's
"instant failure instead of a scan" symptom. This is a transport-level fix (protects
every caller — `SerialManager::manualPortConnect()`, `autoSearchAllProtocols()`,
`autoSearchComPorts()` — not just the wizard).

## `SerialProtocolDispatcher` stays minimal

No new methods, no new state were added to `SerialProtocolDispatcher` by this work —
still exactly protocol registry + discovery triggers + connection-lifecycle triggers,
per its own header doc. See `serial-architecture-after.md` for why it wasn't deleted.

## Error reporting

`WizardStepConnect.qml` already distinguishes `onFailedToConnect` from other signals
and drives its own inline status text (no `Popup` involved, despite earlier task
framing calling it one). `SerialManager`/`SerialProtocolDispatcher` do not currently
distinguish "port busy" from "no device responded" as separate signals — out of scope
here (would touch protocol-detection internals); revisit only if a concrete failure
mode surfaces in testing.

## Violations-table gating (related, same pass)

`Si3kTableGateway.readViolationCounters()` is only meaningful for si3k devices — the
C++ side (`Si3kRangeTableHandler::readViolationCounters()`) already guards with a
`dynamic_cast<ProtocolSi3k*>`, but the two QML call sites (`MainPage.qml`'s
`btnConnect` case 2, `WizardStepDownload.qml`'s download button) called it
unconditionally, so the failure signal fired (and its result `Text` rendered) for
every device type. Both call sites are now gated on `DeviceStatus.modelDevice ===
"si3k"`, matching the established `DeviceStatus.modelDevice`-conditional pattern
already used throughout `DevicePage.qml`. `MainPage.qml`'s two result `Text` elements
also gained the same guard, for defense in depth.
