# Data integrity — DO NOT CHANGE checklist

This is the safety contract for the serial/protocol/storage refactor. Everything listed
here is device protocol/data semantics and **must be byte-for-byte, bit-for-bit,
value-for-value identical** after refactoring. Only the *architecture that calls* this
code may change (ownership, threading, how results are delivered) — never the bytes sent,
the bytes expected, or how a response is interpreted. Verified by direct reading of
source, not inferred — every constant below was grepped and read from the actual files
on 2026-08-17.

## Command frame format (shared by all 3 protocols — currently duplicated 3×, byte-identical)

```
byte 0: 0xF0
byte 1: 0xEA
byte 2: 0xE5
byte 3: command id (uint8_t)
byte 4: data1 (uint8_t)
byte 5: data2 (uint8_t)
byte 6: checksum = (command + data1 + data2) & 0xFF
```
- `AbstractSerialProtocol::calculateChecksum()` (abstractserialprotocol.h:165, `protected`,
  shared) — `command + data1 + data2` truncated to `uint8_t`.
- `Protocol102::buildCommand` (protocol102.cpp:10), `Protocol212::buildCommand`
  (protocol212.cpp:14, **also redundantly redeclares its own identical
  `calculateChecksum`** at protocol212.cpp:9 — same formula, just with an explicit
  `& 0xFF` mask, provably the same result), `ProtocolSi3k::buildCommand`
  (protocolsi3k.cpp:9) — all three produce byte-identical 7-byte frames.
- **Refactor note**: since all three are provably identical, `buildCommand` could be
  hoisted into the shared base class during the refactor **without changing any output
  byte** — this is architecture, not data, and is safe. Do not do this unless it's a
  clean single well-tested change; verify with a byte-comparison test first if attempted.
- `SerialManager::splitCommands()` (serialmanager.cpp) assumes a fixed 7-byte command
  size when splitting a concatenated command buffer — tied to this frame format, do not
  change the `7` constant unless the frame format itself changes (it must not).

## Command ID table (verified from protocol1­02.h / protocol212.h / protocolsi3k.h)

| Command | 102 | 212 | si3k |
|---|---|---|---|
| Handshake | 0x15 | 0x15 | 57 |
| Read state | 0x00 | 0x00 | 0xF0 |
| Read pre-state | 0x00 | 0x00 | 0x00 |
| Write date/time | 0x27 | 0x27 | 50 |
| Apply date/time (commit) | 0x00 (none) | 0x00 (none) | 51 (si3k only — 2-step write) |
| Read EEPROM | 0x07 | 0x07 | 7 |
| Write EEPROM | 0x08 | 0x08 | 8 |
| Read logs | 0x38 | 0x38 | 56 |
| Read log size | 0x37 | 0x37 | 55 |
| Read inspection | 0x15 | 0x15 | 59 |
| Read inspection size | 0x3A | 0x3A | 58 |
| Write inspection | 0x12 | 0x12 | 0x12 |
| Read firmware | 0x3D | 0x3D | = Read EEPROM (7) |
| Read serial number | 0x15 | 0x15 | = Read EEPROM (7) |
| Read control range | 0x0A | 0x0A | = Read EEPROM (7) |
| Save settings (commit to EEPROM) | 0x40 | 0x40 | 0x40 |
| Read temp/humid | 0x14 | 0x14 | 0x00 |
| Total time read (si3k only) | — | — | 54 |
| Set baud rate | 230 | 230 | unsupported (empty command) |
| Reset baud rate | 0x3C | 0x3C | unsupported (empty command) |

Extra raw sub-commands seen inline (not named getters): `Protocol102`/`Protocol212`
`buildSetDateTimeCommands` also sends `0x28`/`0x29` as two follow-up EEPROM-style writes
after the main date/time command (protocol102.cpp:76-77, protocol212.cpp:88-90) — exact
values, do not touch.

## EEPROM address map (verified from the three .h files)

| Field | 102 start/len | 212 start/len | si3k start/len |
|---|---|---|---|
| Log timestamp | 4 / 0 | 0x00 / 0 | (serialNumberStart+4) / 8 |
| Inspection | 0x12 / 4 | 0x12 / 4 | 0x00 / 1 |
| Firmware | 0x00 / 1 | 0x00 / 1 | 107 / 3 |
| Serial number | 0x00 / 1 | 0x00 / 1 | 4 / 4 |
| Timezone | 0x00 / 0 (unsupported) | 0x00 / 0 (unsupported) | 0x50 / 6 |
| Control range | 0x18 / 4 | 0x44 / 8 | 0x26 / 4 |
| Measure interval | 0x00 (unsupported, si3k/212 differ — see below) | 0x20 | 0x3E |
| Start delay | 0x00 (unsupported) | 0x21 | 0x31 |
| Violation counters (si3k only) | — | — | 24 |

Note: 102 reports `getMeasureIntervalEeprom()/getStartDelayEeprom() == 0x00`, which
reads as "unsupported" in context (102 doesn't have these fields) — **do not
"fix"/reinterpret this as a real address 0**, it's the existing sentinel meaning "not
applicable", consistent with how `SerialManager` gates these reads/writes per protocol
capability flags already.

## Parsing functions — off-limits, exact file:line (2026-08-17)

Every one of these implements protocol-specific byte-to-value semantics. Refactor may
change *who calls these and how the result is delivered*, never their logic:

**Protocol102** (protocol102.cpp): `isValidHandshakeResponse:24`, `parseForError:35`,
`parseDeviceType:39`, `parseLogs:136`, `parseLogSize:234`, `parseInspectionDateTime:255`,
`parseInspectionSize:272`, `parseFirmwareVersion:278`, `parseSerialNumber:287`,
`parseTimezone:300`, `parseLogStartEndTime:312`, `parseControlRange:347`,
`parseTemperatureHumidity:423`, `parseControlFlags:460`, `parseBaudRateResponse:508`,
`parseResetBaudRateResponse:515`, `parseDeviceState:597`, `parseDevicePrevState:603`.

**Protocol212** (protocol212.cpp): `isValidHandshakeResponse:28`, `parseForError:44`,
`parseDeviceType:48`, `parseLogs:137`, `parseLogSize:256`, `parseLogStartEndTime:267`,
`parseInspectionSize:283`, `parseInspectionDateTime:293`, `parseFirmwareVersion:304`,
`parseSerialNumber:313`, `parseTimezone:325`, `parseControlRange:339`,
`parseControlFlags:375`, `parseBaudRateResponse:431`, `parseResetBaudRateResponse:437`,
`parseTemperatureHumidity:480`, `parseDeviceState:523`, `parseDevicePrevState:527`.

**ProtocolSi3k** (protocolsi3k.cpp): `isValidHandshakeResponse:24`, `parseForError:36`,
`parseDeviceType:40`, `parseLogs:134`, `parseLogSize:139`, `parseLogStartEndTime:192`,
`parseInspectionSize:291`, `parseInspectionDateTime:302`, `parseFirmwareVersion:345`,
`parseSerialNumber:356`, `parseTimezone:371`, `parseControlRange:381`,
`parseBaudRateResponse:450`, `parseResetBaudRateResponse:456`,
`parseTemperatureHumidity:462`, `parseControlFlags:486`, `parseDeviceState:508`,
`parseDevicePrevState:516`, `parseRangeTable:567`, `parseViolationCounters:708`.

`AbstractSerialProtocol::selectBits()` (abstractserialprotocol.h:169, shared `protected`
helper used by several of the above) — bit-extraction helper, off-limits.

## Higher-level data semantics also off-limits

- `LogProcessor` (src/services/storage/logprocessor.h/.cpp) — turns raw parsed log
  points into `ProcessedLogBatch`; decimation logic in `UnifiedInfoStorage::
  decimateLogToSize`/`cutLogData` operates on *already-parsed* data (filtering/display
  only) — these ARE safe to move/refactor (they're app-level, not protocol parsing), but
  double-check `LogProcessor`'s own internals before touching, it wasn't the focus of
  this pass.
- `data_structures.h` — `Sensors::ReadingType`, `Device::DeviceState`,
  `TableIntervals::RangeTableEntry`, `TableViolations::ViolationCounters`,
  `Data::LogPoint`/`Inspection`, `ProcessedLogBatch` — these type *definitions and their
  field meanings* are part of the data contract; fine to move which class owns an
  *instance* of them, not to change field semantics.
- Baud rate values themselves: standard = **9600**, log-transfer = **115200** (see
  `SerialManager::setHighBaudRate`/`resetSpeed`, already fixed for a reliability bug this
  session — that fix only touched PC-side resync logic and response-byte validation
  target, not the negotiated values or command bytes above).

## What IS safe to change (confirmed by this file's existence)

Everything NOT listed above: object ownership, which thread runs what, how a parsed
result is delivered to its consumer (direct call → typed signal), `SerialManager`'s
internal decomposition, `SerialProtocolDispatcher`'s existence/shape, `UnifiedInfoStorage`
's existence, QML-facing API shape — as long as the bytes going out on the wire and the
interpretation of bytes coming back are provably unchanged.

## Verification method for this refactor

Since there's no test harness or golden-data fixture in this repo (confirmed — no
tests/ directory), the practical verification approach used for this refactor is:
1. Diff every `buildXxxCommand`/`parseXxx` function's body before/after — if a function
   moves file/class but its body is textually unchanged (or only renamed
   local-variable-for-clarity), that's the safety bar.
   before/after logs from a connected device (same device, back-to-back sessions) and
   diff the resulting parsed values (sn, fwVersion, log points, control ranges) — see
   `task-state.md` for whether this was actually performed (requires hardware, not
   available in this sandboxed environment).
