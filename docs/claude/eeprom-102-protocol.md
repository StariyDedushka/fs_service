# Device 102 — EEPROM/protocol reference

Confirmed against the reference implementation
(`/home/leonidas/programming/qt_projects/FSTool/src/serialportmanager.cpp`) and our
own `src/services/serial/protocol102.{h,cpp}`. No command IDs, addresses, or data
formats described here were changed by the EEPROM-corruption fix — this is a
snapshot of the existing, verified-correct protocol, for reference.

## Frame format (same for every command, both codebases)

```
F0 EA E5 <cmd> <data1> <data2> <checksum>
```
7 bytes. `checksum = (cmd + data1 + data2) & 0xFF` — a plain 8-bit additive sum
covering only the command and two data bytes, not the `F0 EA E5` preamble or the
checksum byte itself. A "wake" prefix (`F0 00 00`, then a short delay) is sent
before every such frame — implemented in `SerialTransport::writeFrame()`.

## Commands used by 102

| Command | Byte | Used for |
|---|---|---|
| Handshake / identify | `0x15` | Also reused as read-serial-number and read-inspection command — device identity is returned as an ASCII string (`"102"`/`"212"`/...) starting the response; not read from a documented EEPROM address by either codebase. |
| Read EEPROM | `0x07` | `data1=0, data2=address` |
| Write EEPROM | `0x08` | `data1=value, data2=address` — **value before address**, confirmed identical in both codebases |
| Read control range | `0x0A` | `data1=length, data2=start address` |
| Save settings | `0x40` | `data1=0, data2=0` — no address/payload, just a commit signal |
| Write date/time | `0x27`, plus `0x28`/`0x29` | 3-command sequence, see `buildSetDateTimeCommands()` |
| Write inspection | `0x12` | `data1=0, data2=0x12+shift` (4 iterations, addresses `0x12..0x15`) |
| Read logs / log size | `0x38` / `0x37` | unrelated to this bug |
| Temp/humidity | `0x14` | unrelated to this bug |
| Baud rate | `230` (decimal) | unrelated to this bug |

## EEPROM addresses used by 102 — real vs. placeholder

| Field | Address | Status |
|---|---|---|
| Control-range flags byte | `0x19` | **Real, confirmed against FSTool.** FSTool's read fetches 2 bytes starting at `0x18` but only uses byte `[1]` (i.e. address `0x19`) as the mask; its write targets `0x19` directly. Ours matches. |
| Inspection date (4 bytes) | `0x12`–`0x15` | Real, used by `writeInspectionDate()`. Shared address range with FSTool's verification-date bytes (not model-gated in either codebase). |
| Firmware version start | `0x00`, length 1 | **Read-only placeholder — never actually read or written** (no call site sends this in either codebase's 102 path in a way that matters here). |
| Serial number start | `0x00`, length 1 | Same as above — placeholder, not a confirmed real address. |
| Timezone start | `0x00`, length 0 | Length 0 means the read loop that would use it never actually iterates — effectively inert. |
| **Measure interval** | `0x00` | **Was an unresearched placeholder, unconditionally written — this was the bug.** Fixed: 102 now declares it doesn't support this field at all (`supportsMeasureInterval() == false`), matching its own already-stubbed read side. |
| **Start delay** | `0x00` | Same as above (`supportsStartDelay() == false`). |

Contrast: `Protocol212` (`0x20`/`0x21`) and `ProtocolSi3k` (`0x3E`/`0x31`) both have
real, distinct, independently-researched addresses for measure interval/start delay,
*and* working read implementations — confirming 102 is the outlier, not the norm.

## Control-range write algorithm (102)

1. UI packs the selected temperature/humidity ranges into per-sensor
   lower/upper pairs (`DeviceStatus.setControlRange`).
2. `Protocol102::rangesToFlags()` converts the pair into a single bitmask byte
   against fixed boundary tables `{2,8,15,25,30}` (temperature, bits 0-3) and
   `{20,30,50,65,80}` (humidity, bits 4-7) — bit `i` set whenever the requested
   range fully covers boundary segment `i`.
3. `buildWriteControlSettingsCommand()` emits exactly two commands, concatenated:
   - `buildSetControlFlagsCommand(flags)` → `buildWriteEepromCommand(flags, 0x19)`
     → `F0 EA E5 08 <flags> 19 <checksum>`
   - `buildSaveSettingsCommand()` → `F0 EA E5 40 00 00 40`
4. Both are sent as one `QByteArray` via `SerialTransport::sendCommands()`, which
   splits and sends them individually with a 70ms inter-command delay.

This matches FSTool's algorithm one-for-one: single mask byte to `0x19`, then
`saveSettings()`. FSTool additionally has a `delay(300)` between the two writes
(ours uses a flat 70ms for all inter-command gaps) — a real but secondary timing
difference, not part of this fix (see `eeprom-102-forensics.md`'s confidence table).

## Verification / read-back

Neither FSTool nor our implementation reads back the control-range byte after
writing it to confirm success — both trust that the bytes were written to the wire
(`waitForBytesWritten`) with no device-side ACK check and no read-back comparison.
This is pre-existing, matched behavior on both sides — not part of this bug, and not
changed by this fix (adding read-back verification would be a real behavior change
beyond the scope of "make 102 stop writing to an address it has no business
touching").

## Checksum

`(command + data1 + data2) & 0xFF` — identical in both codebases, no CRC, covers
only those 3 bytes. Confirmed via direct source comparison (`calculateChecksum()`
in `abstractserialprotocol.h` vs. `createCommand()` in FSTool's
`serialportmanager.cpp`).
