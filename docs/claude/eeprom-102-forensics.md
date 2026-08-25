# EEPROM 102 corruption — forensic analysis

**Reported symptom**: after a settings-write operation on a device model "102", the
device's identification/handshake response can become permanently unreadable — the
first byte of the response to the handshake command becomes `0x00` and stays that
way, requiring reflashing.

**Method**: direct source comparison between our implementation
(`fs_service/src/services/serial/`) and the reference application
`/home/leonidas/programming/qt_projects/FSTool` (`src/serialportmanager.cpp`,
`src/deviceinfostorage.cpp`), plus internal cross-checks within our own codebase
(comparing 102's implementation against 212's and si3k's for the same operations).
No real device was written to at any point during this investigation.

## Root cause chain

### 1. `Protocol102`'s measure-interval/start-delay EEPROM addresses are unresearched placeholders — CONFIRMED

`src/services/serial/protocol102.h`:
```cpp
uint8_t getMeasureIntervalEeprom() const override { return 0x00; }
uint8_t getStartDelayEeprom() const override { return 0x00; }
```
Both point at the **same** address, `0x00` — which is also what `Protocol102`
independently uses as a "not implemented" placeholder for two entirely unrelated
fields in the same file (`getFirmwareEepromStart() = 0x00`,
`getSerialNumberEepromStart() = 0x00`). The read side for measure interval/start
delay is entirely stubbed:
```cpp
QByteArray Protocol102::buildReadMeasureIntervalCommand() const { return QByteArray(); }
QByteArray Protocol102::buildReadStartDelayCommand() const { return QByteArray(); }
```
i.e. 102 was never actually wired up to read these values from a device at all.

Compare `Protocol212`/`ProtocolSi3k`, both of which have real, distinct,
independently-researched addresses **and** working read implementations:
```cpp
// protocol212.h
uint8_t getMeasureIntervalEeprom() const override { return 0x20; }
uint8_t getStartDelayEeprom()      const override { return 0x21; }
// protocolsi3k.h
uint8_t getMeasureIntervalEeprom() const override { return 0x3E; }
uint8_t getStartDelayEeprom()      const override { return 0x31; }
```
Both have a real `buildReadMeasureIntervalCommand()`/`buildReadStartDelayCommand()`
body, not a stub. **102 is the only protocol where these fields were never actually
implemented**, and its `0x00` "address" is not a real EEPROM location for this
purpose — it's the same lazy default used for two other never-implemented fields.

### 2. `SerialManager::writeMeasureInterval()`/`writeStartDelay()` have no protocol-capability guard — CONFIRMED

`src/services/serial/serialmanager.cpp`:
```cpp
void SerialManager::writeMeasureInterval(int minutes)
{
    if (!m_protocol) return;
    QByteArray command = m_protocol->buildWriteEepromCommand(
        static_cast<uint8_t>(minutes), m_protocol->getMeasureIntervalEeprom());
    sendCommands(command);
}
// writeStartDelay() is identical in shape, using getStartDelayEeprom()
```
Both unconditionally build and send an EEPROM write, for **every** protocol,
regardless of whether that protocol actually supports the field. Contrast with the
sibling method `writeControlRange()` in the same file, which correctly filters per
field:
```cpp
if (m_protocol->hasControlRange(type) && ranges.contains(type)) { ... }
```
`writeMeasureInterval`/`writeStartDelay` are the *only two* of `SerialManager`'s five
`write*` methods with no such guard (confirmed via an exhaustive grep of every
`SerialManager::write*` definition — `writeDateTime`, `writeControlRange`,
`writeMeasureInterval`, `writeStartDelay`, `writeInspectionDate`; the other three are
either always-safe real implementations or already correctly guarded).

### 3. `writeAllSettings()` calls both unconditionally, for every protocol — CONFIRMED

```cpp
void SerialManager::writeAllSettings(...) {
    writeDateTime(dateTime);
    writeControlRange(ranges);
    writeMeasureInterval(measureInterval);   // <-- always runs, even for 102
    writeStartDelay(startDelay);             // <-- always runs, even for 102
    writeInspectionDate();
    emit settingsWriteFinished();
}
```

### 4. The single, universal "apply settings" UI button feeds it a value of exactly 0 for 102 — CONFIRMED

`src/ui/qml/DevicePage.qml`: `intervalField`/`delayField` are hidden for anything but
si3k (`enabled: DeviceStatus.modelDevice === "si3k"`, `visible: enabled`) — never
populated for a 102 session. The single "Записать настройки" button
(`DevicePage.qml:439-450`, the *only* call site for `applyDeviceSettings()` anywhere
in the QML tree — confirmed via a full-project grep) unconditionally does:
```js
DeviceStatus.measureInterval = parseInt(intervalField.contents)  // parseInt("") = NaN
DeviceStatus.startDelay = parseInt(delayField.contents)          // parseInt("") = NaN
DeviceStatus.applyDeviceSettings()
```
`intervalField.contents`/`delayField.contents` are `LabeledField.qml`'s
`TextInput.text`, which defaults to `""` when never populated (nothing sets it for a
non-si3k model). `parseInt("")` is `NaN` in JavaScript. Assigning a JS `NaN` to a
`Q_PROPERTY(int measureInterval WRITE setMeasureInterval)` goes through Qt/QML's
standard JS-number-to-C++-int marshalling, which follows ECMAScript's `ToInt32`
semantics — `ToInt32(NaN) = 0`. So `DeviceStatus::setMeasureInterval(0)` and
`setStartDelay(0)` are called, unconditionally, on *every* "apply settings" click on
a 102 device, regardless of what the user actually changed (date/time, control
range, or anything else).

### 5. End-to-end: the exact wire bytes sent — CONFIRMED

`DeviceStatus::applyDeviceSettings()` captures `m_measureInterval`/`m_startDelay`
(now `0`/`0`) and calls `writeAllSettings(dt, ranges, 0, 0)`. For a 102 device this
produces, via `Protocol102::buildCommand(0x08, 0, 0x00)`:
```
F0 EA E5 08 00 00 08
```
(command `0x08` = write-EEPROM, value byte `0x00`, address byte `0x00`, checksum
`(0x08+0x00+0x00)&0xFF = 0x08`) — **sent twice** (once from `writeMeasureInterval`,
once from `writeStartDelay`, both targeting the same placeholder address `0x00`).

## Cross-reference against FSTool (the reference implementation)

Full trace in the investigation transcript; key findings:

- FSTool's 102 write path (`SerialPortManager::writeControlSettings()`'s `DEV_1XX`
  branch) performs **exactly one** write for a 102 device: a single byte to address
  `0x19` (the control-range mask), followed by `saveSettings()` (command `0x40`, no
  address/payload). **FSTool never writes a measure-interval or start-delay value
  for a 102 device anywhere in its source** — a repo-wide grep of every
  `writeToFlashByte`/`createCommand(0x08, ...)` call site in FSTool found only
  addresses `0x19` (102 control range), `0x4D`/`0x12-0x15` (verification date,
  shared/ungated across models), and `0x44-0x4B` (212 control ranges only).
  **Address `0x00` is never written by FSTool, for any device, under any
  operation.**
- FSTool's frame format (`F0 EA E5 <cmd> <data1> <data2> <checksum>`, checksum =
  `(cmd+data1+data2)&0xFF`, covering only those 3 payload bytes) matches ours
  exactly — no discrepancy in framing, byte order, or checksum algorithm.
- FSTool's EEPROM-write primitive puts the **value** in `data1` and the **address**
  in `data2` (`createCommand(0x08, byte, address)`) — this matches our
  `buildWriteEepromCommand(value, shift)` → `buildCommand(0x08, value, shift)`
  exactly. No byte-order/parameter-transposition discrepancy exists between the two
  codebases.
- FSTool's own `getControlFlagsEeprom`-equivalent address (`0x19`) matches ours
  exactly — this part of the implementation was already correct (fixed in an earlier
  session, per the existing code comment on `Protocol102::getControlFlagsEeprom()`
  cross-referencing this same FSTool behavior).
- FSTool waits `delay(300)` after its one 102 EEPROM write, before `saveSettings()`.
  Our `SerialTransport::sendCommands()` uses a flat 70ms inter-command delay
  regardless of command type. This is a real timing difference — flagged below as a
  secondary, lower-confidence finding, not the primary cause.
- Neither FSTool's source nor any documentation available to this investigation
  states explicitly what is physically stored at EEPROM address `0x00` on a real 102
  device, or that it holds the handshake/identification byte specifically.

## What is and isn't confirmed

| Finding | Confidence |
|---|---|
| `writeMeasureInterval`/`writeStartDelay` fire unconditionally for every protocol, no capability check | **CONFIRMED** (direct code read) |
| `Protocol102`'s addresses for these fields are an unresearched `0x00` placeholder, not a real address | **CONFIRMED** (internal cross-check vs. 212/si3k, which have real addresses + working reads) |
| FSTool never writes to address `0x00` for a 102 device, under any operation | **CONFIRMED** (exhaustive grep of FSTool's only EEPROM-write primitive) |
| The UI's hidden fields produce `NaN` → `0` for both values on every "apply settings" click for 102 | **CONFIRMED** (direct QML/JS trace; `NaN`→`int 0` is standard ECMAScript `ToInt32` behavior, applied by Qt's QML/C++ marshalling) |
| The exact wire bytes sent are `F0 EA E5 08 00 00 08`, twice, targeting address `0x00` | **CONFIRMED** (direct trace through `buildCommand`) |
| Address `0x00` on a real 102 device physically holds (part of) the handshake/identification data, so this write is what corrupts it | **HIGH CONFIDENCE, not CONFIRMED** — no source (ours or FSTool's) documents what is physically at address `0x00`; this is inferred from (a) our own code's *other* unrelated stub getters also defaulting to `0x00`, which may just reflect the same "never implemented" laziness rather than genuine knowledge of the memory map, and (b) the fact that FSTool never touches this address at all. Regardless of the precise physical meaning of address `0x00`, the write itself is unambiguously wrong: an unresearched, always-unconditional, twice-repeated write to an address FSTool's reference implementation never touches. |
| The 70ms vs. 300ms inter-command delay difference contributes to reliability issues | **POSSIBLE** — a real discrepancy, but doesn't explain the specific, reproducible `0x00` value as precisely as the address+value bug above; not treated as part of the fix unless further evidence emerges. |

## Why this reproduces on (almost) every settings write, not just occasionally

`DevicePage.qml`'s "Записать настройки" button has no per-model gating and is the
only way to reach `applyDeviceSettings()`. Any settings-write action on a connected
102 device — even one where the user only changed the date/time or the control
range — also silently triggers this write. This matches the severity described:
not a rare edge case, but a near-guaranteed corruption on routine use.

## Fix (applied after this analysis, in a separate commit-worthy change)

See `eeprom-102-protocol.md` for the corrected protocol picture and
`eeprom-102-testing.md` for the regression tests added. Summary: added two explicit,
independent per-protocol capability declarations (`AbstractSerialProtocol::
supportsMeasureInterval()` / `supportsStartDelay()`, both default `true`, both
overridden to `false` in `Protocol102`) and guarded `SerialManager::
writeMeasureInterval()`/`writeStartDelay()` each with its own flag — kept as two
methods rather than one combined one, since a protocol could plausibly support only
one of the two fields. Matches the same pattern `writeControlRange()` already uses
for its own per-field capability check (`hasControlRange()`). No command IDs,
addresses, checksums, or any other protocol constant were changed. 212 and si3k are
unaffected (their capability flag defaults to `true`, matching their existing real
implementations).
