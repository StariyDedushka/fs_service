# EEPROM 102 — regression testing

## Why a mock, not real hardware

This bug class (an unconditional, unguarded EEPROM write) is destructive if wrong —
per the investigation's explicit constraint, no automated test may touch a real
device. `tests/serial/test_protocol102_eeprom.cpp` never opens a serial port.

## `TestableSerialManager` — the mock seam

`SerialManager::sendCommands()` was made `virtual` (a zero-behavior-change addition
— nothing overrode it before, so no existing code path changes). The test defines:

```cpp
class TestableSerialManager : public SerialManager {
public:
    QList<QByteArray> sentCommands;
    void sendCommands(const QByteArray &commands) override {
        sentCommands.append(commands);
    }
};
```

This intercepts every command `SerialManager` would otherwise hand to
`SerialTransport` (and from there, a real `QSerialPort`), recording it instead. No
`SerialTransport`/`SerialConnectionManager` changes were needed — those classes are
untouched, and `SerialManager`'s existing constructor/threading model is unchanged.
This was a deliberate scope decision: introducing a fully mockable transport
interface (an `ISerialTransport` abstraction, dependency-injected into
`SerialManager`) would be architecturally cleaner but touches significantly more
surface area than this fix needs — the `sendCommands()` override is sufficient to
prove the actual defect (an EEPROM write reaching the wire) is gone, without
reworking unrelated, currently-correct serial architecture.

## Test cases (`tests/serial/test_protocol102_eeprom.cpp`)

1. `protocol102_doesNotSupportMeasureInterval` / `protocol102_doesNotSupportStartDelay`
   — the two independent capability flags themselves.
2. `protocol212_supportsMeasureInterval` / `protocol212_supportsStartDelay` /
   `protocolSi3k_supportsMeasureInterval` / `protocolSi3k_supportsStartDelay` —
   confirms the fix doesn't accidentally disable either field for protocols that
   actually implement it.
3. `writeMeasureInterval_onProtocol102_sendsNothing` /
   `writeStartDelay_onProtocol102_sendsNothing` — **the core regression test**: calls
   the exact methods that used to corrupt EEPROM address `0x00`, asserts
   `sentCommands` stays empty.
4. `writeAllSettings_onProtocol102_writesEverythingExceptIntervalAndDelay` — exercises
   the real, full `writeAllSettings()` call the "Записать настройки" button
   triggers, with `measureInterval=0, startDelay=0` (the exact values the buggy UI
   path produces). Inspects every 7-byte frame actually sent and asserts none of
   them is `cmd=0x08` targeting `address=0x00` — the literal corruption pattern.
   Confirms date/time, control-range, and inspection-date writes still happen
   normally.
5. `writeMeasureInterval_onProtocol212_sendsWriteEepromCommand` — sanity check that
   212 (which does support this field) still sends a correct, real EEPROM write to
   its own real address (`0x20`), proving the guard is selective, not a blanket
   no-op.

## Verifying the test actually catches the bug

Before finalizing, the guard in `SerialManager::writeMeasureInterval()` was
temporarily removed and the suite re-run: 2 of 9 tests failed, both reporting
exactly the corruption pattern (`"An EEPROM write (cmd 0x08) targeted address
0x00"`). The guard was then restored and the full suite re-confirmed green. This
confirms the tests are a real regression guard, not a tautology that would pass
regardless of the fix.

## Running

```
cmake --build . --target test_protocol102_eeprom
ctest -R test_protocol102_eeprom --output-on-failure
```
Wired into the root `CMakeLists.txt` via `option(BUILD_TESTING ON)` +
`enable_testing()` + `add_subdirectory(tests)` — runs as part of a normal build; no
extra setup needed. This is the first test target in this project; `tests/` and
`tests/CMakeLists.txt` are new.

## What this does **not** cover

- Real device behavior — cannot be tested without hardware, and per the explicit
  restriction, must not be tested by writing a real 102's EEPROM even manually
  until this fix has been reviewed.
- The FSTool-confirmed 70ms-vs-300ms inter-command timing difference
  (`eeprom-102-forensics.md`'s "POSSIBLE" finding) — not part of this fix, not
  tested here.
- `Protocol212`'s/`ProtocolSi3k`'s control-range write paths — unaffected by this
  bug, not newly tested (only measure-interval/start-delay, and only as a sanity
  check that they still work).
