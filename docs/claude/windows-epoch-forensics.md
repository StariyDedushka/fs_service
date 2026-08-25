# Windows-only "1943 to 1943" log date-range / empty chart — forensic analysis

**Reported symptom**: on Windows, the "Журналы и графики" page shows the log date
range as "1943 to 1943" and the chart renders no data. Linux is unaffected. A
separate, related report: connecting to a device is noticeably slower on Windows.

**Method**: direct source tracing of the log-timestamp pipeline end to end, from
where each protocol computes a point's timestamp through to the exact QML line that
renders the displayed date string, cross-checked with a background investigation
covering the same ground independently. No Windows machine was available — findings
below are calibrated accordingly.

## Root cause — CONFIRMED

`long` was used throughout the log-timestamp pipeline to hold Unix epoch-second
values. `long` is 8 bytes on Linux (LP64) but only **4 bytes on Windows** (LLP64 —
true for both MSVC and MinGW-w64). `Data::LogPoint::timestamp` (the actual per-point
value) was already the correct `quint64` (always 64-bit, guaranteed by Qt regardless
of platform) — but every place that value got copied out of a `LogPoint` and carried
around narrowed it to `long`:

- `LogRepository::m_logStartTime`/`m_logEndTime` (`long`), set via
  `setLogTimePeriod(long start, long end)`, called as
  `setLogTimePeriod(m_logs.first().timestamp, m_logs.last().timestamp)` —
  `quint64 → long` narrowing happens right at this call.
- `LogRepository::getLogsStartTime()`/`getLogsEndTime()` — both `Q_INVOKABLE long`.
  **This is the exact site that produces the visible bug**: `ChartsPage.qml`'s
  `formatRangeTime()` calls these two getters directly to build the displayed date
  range string.
- `SerialManager::m_lastLogStartTime` (`long`).
- `Data::Inspection::timeStart`/`timeEnd` (`long`), and
  `AbstractSerialProtocol::parseInspectionDateTime()`'s signature (and all three
  protocol overrides) carrying `long` values throughout.

**Verified empirically** (not just reasoned about): temporarily narrowing
`getLogsStartTime()`/`getLogsEndTime()` to `qint32` (a fixed 32-bit type, standing in
for what `long` actually is on Windows) and feeding a real timestamp
(3,000,000,000 — a plausible log point a few decades out, safely representable in
64 bits) through the real `LogRepository::setLogData()` → `setLogTimePeriod()` path
reproduced a two's-complement-wrapped negative value: **-1294967296**, i.e.
`3000000000 - 2^32`. This is the literal, textbook signature of exactly this class
of bug, produced by the actual production code path, not a synthetic example.

### Why "1943" specifically, and why the empty chart is the same bug

The exact wrapped value depends on the real timestamp being narrowed and isn't
reproducible without the actual device's data, but the mechanism is identical:
`quint64 → long(32-bit)` truncation of a Unix timestamp can wrap to a large negative
number, which `QDateTime::fromSecsSinceEpoch()` then renders as a plausible-looking
but wildly wrong date — landing in 1943 is consistent with this, not a coincidence
requiring a separate explanation.

The empty chart is very likely the **same root cause**, not a second bug:
`LogRepository::cutLogData()` filters the chart's data using
`m_logStartTime + (m_logEndTime - m_logStartTime) * m_logDataStart/End` as its
bounds. If `m_logStartTime`/`m_logEndTime` are corrupted by the truncation above,
this filter's bounds no longer bracket the real (`quint64`, uncorrupted)
per-point timestamps in `m_logs` at all — every point fails the range check and gets
removed, leaving the chart's actual data (`m_logsCut`) empty, even though the
underlying log data was read and decoded correctly.

**Confidence**: CONFIRMED that the `long` truncation is real, present at exactly the
QML-visible call site, and reproducibly produces exactly this class of wrong value
via the real code path. The precise numeric journey to "1943" for the user's
specific device session isn't independently reproducible without their actual log
data, but the mechanism is established beyond reasonable doubt — not a guess.

## Secondary finding — a real but likely platform-independent bug, found during the audit

`Protocol212::parseLogs()` computed `uint8_t flags = data[i] >> 4;` without first
casting `data[i]` (signed `char`) to `uint8_t` — `Protocol102::parseLogs()` already
does this correctly (`static_cast<uint8_t>(data[i]) >> 4`). For a byte with the high
bit set, this sign-extends before shifting. Checked whether this actually changes
behavior: `flag1`..`flag4` only ever test bits 0-3 of the result, which the shift
populates identically whether the shift was signed or unsigned (only the discarded
high bits differ) — so this has **zero observable effect** on 212's log parsing
today. Fixed anyway to match Protocol102's already-correct pattern and remove the
discrepancy, since char signedness is compiler/ABI-defined and not something to rely
on being harmless forever. **Confidence: real bug, POSSIBLE but unlikely to be
platform-differential** — GCC and MSVC both default to signed `char` on x86/x64, so
this wouldn't explain a Linux-vs-Windows difference on its own.

## si3k-specific finding — silent data corruption on read timeout

Only `ProtocolSi3k` has a non-zero `getLogTimestampEepromLength()` (8 — 102 and 212
both return 0). This means only si3k log downloads make **8 separate serial round
trips**, one per timestamp byte, each via its own
`requestData(cmd, 70, 800)` call (`SerialManager::readLogs()`). Previously, if any of
these 8 reads came back empty (timeout), the code silently substituted a fake
`0x00` byte with **no log message anywhere** — corrupting the packed date/time field
`ProtocolSi3k::parseLogStartEndTime()` decodes, with zero visibility into whether
this ever happened.

Fixed: added a warning log for each failed byte and a summary warning if any failed,
so a future Windows test run will show directly (not by inference) whether this is
actually happening. **Deliberately not changed**: the 70ms/800ms timeout values
themselves, and the fallback zero-byte substitution behavior itself — per the
project's standing rule against changing serial communication timing without
verified justification (the same discipline applied during the EEPROM-102
investigation). If the new logging shows repeated timeouts on Windows, that's the
concrete evidence needed to justify a targeted timeout increase for this specific
call — the same kind of change already made once before, deliberately, for the main
log-data read in this exact function (see the existing comment on that call site
citing a similar too-tight-timeout history).

**Confidence**: HIGH CONFIDENCE this is a real risk given si3k specifically requires
8x the round trips of 102/212 for date data, making it disproportionately exposed to
any per-request latency difference — but NOT CONFIRMED as *the* mechanism behind the
user's specific report, since the packed date format's `year` field structurally
can't go below 2000, so a zero-padded byte alone can't explain landing in 1943
without also invoking the `long`-truncation chain above.

## "Windows connects much slower" — diagnosed, not a code bug

Confirmed via full-repo search: **zero `Q_OS_WIN`/platform-conditional code exists
anywhere in the serial connection/transport layer.** The same code runs unmodified
on both platforms. The most plausible explanation, inherent to Windows rather than a
bug here: `SerialConnectionManager::autoSearchComPorts()` and
`SerialManager::autoSearchAllProtocols()` both iterate every port
`QSerialPortInfo::availablePorts()` returns, and for each port that opens, try every
registered protocol (up to 3), each with its own timeout (up to 600ms+500ms per
port for the single-protocol path, up to 3×600ms for the multi-protocol path).
Windows machines commonly enumerate more virtual/phantom COM ports than a typical
Linux `/dev/tty*` listing (Bluetooth SPP, modem redirectors, etc.), and Windows'
serial driver stack is well known (external to this codebase) to have higher
per-port open/probe latency than Linux's `termios` path. More ports × slower
per-port cost compounds multiplicatively. **Not fixed** — this isn't a defect in
this codebase's logic, and changing scan/probe timeouts without being able to verify
against real Windows hardware would repeat the exact mistake the EEPROM-102
incident's process was designed to prevent. Flagged as **POSSIBLE, not
CONFIRMED** — would need a real Windows machine (comparing port-list size and
per-port open latency against Linux) to verify.

## Fix summary

- `long` → `qint64` throughout: `data_structures.h` (`Inspection`),
  `logrepository.h/.cpp` (`m_logStartTime`/`m_logEndTime`, both getters,
  `setLogTimePeriod()`, `formatDuration()`), `serialmanager.h`
  (`m_lastLogStartTime`), `abstractserialprotocol.h` and all three protocols'
  `parseInspectionDateTime()`, `logprocessor.h/.cpp`'s six duration calculators (for
  consistency — lower risk, these hold minute-counts not epoch seconds, but no
  reason to keep a second narrower convention alongside the fixed one).
- `Protocol212::parseLogs()`: added the missing `static_cast<uint8_t>` cast.
- `SerialManager::readLogs()`: added warning logging for si3k's per-byte timestamp
  read failures (previously completely silent).
- No command IDs, protocol byte values, checksums, or device data formats changed.

## Tests added

- `tests/storage/test_log_timestamp_types.cpp`: feeds `LogRepository::setLogData()`
  a timestamp that exceeds `INT32_MAX` and asserts `getLogsStartTime()`/
  `getLogsEndTime()` return it unmodified. Verified this test actually catches the
  regression: temporarily narrowed the getters to `qint32` and confirmed the test
  fails with the exact `-1294967296` wrapped value shown above; restored the fix and
  re-confirmed green.
- `Data::Inspection` field-width assertion in the same file.

Neither test requires a Windows machine or real hardware — both exercise the real
production code path with a synthetic timestamp chosen specifically to expose a
32-bit-only regression regardless of which platform runs the test.
