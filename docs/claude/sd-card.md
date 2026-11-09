## 2026-11 correction: the card DOES identify the device

Earlier passes in this file concluded "the SD container format carries no
model-identifying marker". That was wrong: it came from looking only at the data
stream, not at the 512-byte block headers. The customer's Delphi reference
(`U_SDMap.pas`, `THeader`) and a real FARMSIBSD card confirm every data block starts
with `01 AA BB CC` followed by:

- 0x04/0x08 block byte/sector lengths;
- 0x10..0x1F THSN: model (`102`/`212`) + spaces + six serial digits;
- 0x2C..0x2F factory calibration date;
- 0x70..0x75 / 0x80..0x85 first/last data timestamps (day+minute since 2015).

`SdBlockHeaderParser` (`sdblockheader.h/.cpp`) decodes that; `SdLogExtractor` now
returns every header plus a per-record header index; `splitByHeader()` separates one
card's blocks per device; `SDManager` groups them into selectable devices (model,
serial, sessions) and recovers 212 control ranges from the nibble 4/5 ServicePoints
that used to be dropped as "unclassified". Reports then use the right template,
serial number and "Следующая поверка" = factory date + 2 years.

Verified on a real card: 8x 102 №000036 + 3x 212 №000022 in one TH_Data.bin; the 212
batch has no zero dips once parsed separately (tests/serial/test_sd_block_headers.cpp,
and docs/customer-testing-2026-09-29.md for the full result). Remaining gap: 102
control ranges live inside its data records, not in `$40/$50` ServicePoints, so SD
reports for a 102 still show no range.
# SD card log reading (102/212)

Status: backend implemented; a real read against actual hardware confirmed the
timestamp fix works and surfaced (then fixed) a second real issue — see "Root cause:
old sessions, not corruption" below. First feature area in this refactor actually
exercised against genuine device/SD output rather than only synthetic tests.

## Root cause: old sessions, not corruption (fixed)

User report against a real file: extraction produced a batch spanning "more than a
month" when the actual logged period was a couple of days, with ~99% of points looking
bogus. Diagnostic logging (ServicePoint anchor dates + backward-jump count) resolved
this immediately once run against the real file:

```
26 ServicePoint anchor(s), 9 distinct calendar dates: 01.05, 04.05, 05.05, 06.05, 07.05,
08.05, 18.05, 16.08, 17.08 (all 2026) — most sessions a few minutes long, clustered in a
15:30–16:50 afternoon window; one longer session on 18.05; the device's own live clock
read "Tue Aug 18 2026" during the same run.
```

This ruled out the "byte-misalignment cascade" hypothesis (garbage from misaligned
reads would produce essentially random day/minute values, not 9 clean, plausible,
tightly-clustered 2026 dates) and confirmed the other one: **the SD card was carrying
several old test/calibration sessions from May 2026 alongside the real, current session
on Aug 16–17** — all of it real, correctly-decoded data, just mostly not what the user
wanted to see by default. The "backward jumps" in file order (5 of 25 transitions) are
consistent with this: if short sessions are written into fixed, reused slots, byte
position simply doesn't track recording date.

Two fixes landed together, both in `SDManager::onExtracted()`:

1. **Sort the batch by timestamp.** File order isn't chronological order for SD data
   (confirmed above) — `LogRepository`/the chart assume chronological order, since a
   single continuous serial read always produces that naturally. Without this, the chart
   would zigzag between May and August, and the previous first()/last()-based period
   bounds could be silently wrong (this run's shown period, "07.05.2026 15:32 to
   16.08.2026 15:53", was missing the 01.05.2026 data entirely — the true minimum —
   purely by coincidence of file order).
2. **Hard-discard everything before the most recent contiguous session** (revised —
   an earlier pass only defaulted the chart's view to it via `recommendedTimeRange()`
   while keeping older sessions reachable through the slider; the user explicitly asked
   for the card to be treated as holding *only* the latest measurement period, so older
   points are now dropped from the batch outright, before `LogRepository` ever sees
   them). After sorting, the boundary is found by scanning backward from the newest
   point for the first gap over 6 hours (comfortably larger than any real measurement
   interval, comfortably smaller than the multi-day gaps between sessions here);
   everything before that point is discarded and only logged (`SD: discarding N
   point(s)...`), not exposed anywhere in the UI.

The diagnostic logging (per-day anchor counts, backward-jump count, full anchor
sequence) was left in place rather than stripped out — low cost, and this is exactly the
kind of thing that's fast to explain from a log line and slow to re-derive from scratch
if a similar-looking report comes in again against a different file.

**Still open**: the "byte-misalignment cascade" mechanism itself (`sdlogextractor.h`'s
doc comment, point 1) is real and unfixed — it just didn't happen to be the cause this
time. If a future report shows genuinely implausible dates/values (not just "too much of
it"), that's the next place to look.

## QML page

`src/ui/qml/SDCardPage.qml`, added as the last tab in `Main.qml` ("SD-карта", index 6).
No file picker — the read button reads whatever `SDManager.cardFilePath` currently holds
(see "Card presence" below). **Deliberately independent of any connected device** — an
earlier pass used `DeviceStatus.modelDevice` for the model type, which the user asked to
remove (the card can be present with no device around at all); a `CustomComboBox` model
selector (`"102"`/`"212"`) on the page supplied it instead for a while.

**Model selector removed entirely** (later pass, per explicit user request: "All SD
cards are proposed to be equally coded"). Confirmed true for *reading*: `Protocol102::
parseLogs()`/`Protocol212::parseLogs()` are structurally identical and the SD container
format carries no model-identifying marker to auto-detect from either way (see "Source of
truth" above) — so which protocol instance decodes the bytes never mattered. It's *not*
fully true one level up, though: the model also used to select which report/export
template applied (`ExportManager::setActiveTable`/`setActivePdf`, which really do differ
between `PdfExporter102`/`PdfExporter212`). Asked the user directly rather than guessing;
the answer was to fix this on the "102" template unconditionally rather than adding any
other selection UI — `SDCardPage.qml`'s `readonly property string sdReportModel: "102"`
is passed to `SDManager.readFile()` in place of the old combo box's value, and
`ApplicationContext`'s existing `SDManager::logDataReady` handler (which calls
`m_sdManager->lastModelType()` to drive `setActiveTable`/`setActivePdf`) needed no change
— it already just reads back whatever `readFile()` was called with. **Known tradeoff,
accepted deliberately**: an SD card actually written by a real 212 device now produces a
report using the 102 template/labeling, not a 212-specific one.

Statistics (file size, read duration, entry count, covered time period — now describing
just the retained latest session) are exposed as `SDManager` `Q_PROPERTY`s
(`lastFileSize`/`lastReadDurationMs`/`lastEntryCount`/`lastPeriodStart`/
`lastPeriodEnd`), updated atomically via `statisticsChanged()` right before
`logDataReady()` fires each successful read.
`MainPage.qml`'s "Журналы и графики" tab gate (`dataReceived`) also listens for
`SDManager::logDataReady`, not just the serial path's `logsReadFinished` — otherwise a
successful SD import would populate `LogRepository` with no way to see the result.

## Card presence (independent of device connection)

`SDManager` polls `QStorageInfo::mountedVolumes()` every 2 seconds (`m_presenceTimer`,
started in the constructor, plus one immediate check so the initial state doesn't wait
for the first tick) looking for a volume named `FARMSIBSD` — completely independent of
`SerialManager`/`DeviceStatus`/any device connection, matching the user's explicit
requirement that the card can be present with no device even in the room. Exposes:
- `cardPresent` (`bool`) — true as soon as a `FARMSIBSD`-named volume is mounted.
- `cardVolumeName` (`QString`, `CONSTANT`) — always `"FARMSIBSD"`; exists so the QML page
  can display the expected/matched name without hardcoding the string itself.
- `cardFilePath` (`QString`) — the discovered `TH_Data.bin`-matching file's path, empty
  if the volume isn't mounted or no matching file was found on it; the read button gates
  on this being non-empty, not just on `cardPresent`.

All three replace the old one-shot `Q_INVOKABLE findDefaultDataFile()`, which only ever
scanned when the button was clicked — this needed to become reactive so the button (and
the "card detected" status line on the page) light up as soon as the card shows up,
without requiring a click first. `QStorageInfo::mountedVolumes()` plus a small
`QDir::entryList()` are cheap local OS calls; polling them every 2 seconds directly on
the main thread (not the worker thread `SDReaderWorker` uses for the actual file read)
was judged fine — nowhere near the cost of the file read itself.

## What this is

102/212 devices write logs to an SD card as well as (or instead of) transferring them
over serial. This adds a second, optional source for the exact same kind of log data
`SerialManager::readLogs()` already produces — feeding the exact same existing pipeline
(`AbstractSerialProtocol::parseLogs()` → `ProcessedLogBatch` → `LogRepository`), not a
parallel one. Nothing about device commands, protocol byte formats, or how logs get
decoded once extracted was touched.

## Source of truth

Ported from a reference C# tool (`THDataParser/Form1.cs`, provided by the user) that
reverse-engineered the SD file's container format by trial and error against real
hardware — its own comments say as much ("не знаю почему так, нигде про это не нашел").
`SdLogExtractor::extract()` (`src/services/serial/sdlogextractor.cpp`) is a **literal,
byte-for-byte port of that tool's file-walking control flow**, not a reinterpretation.
Two quirks in the reference were preserved deliberately rather than "fixed":

1. **Whenever a block's leading byte is exactly 0x02 or 0x03**, the next byte is always
   consumed to check it against 0xA5, regardless of match. If it doesn't match, that
   byte is discarded (never stored) and the block falls through to unclassified-block
   handling with a *fresh* read starting from its second byte. Consequence, confirmed
   by the verification harness: **a genuine `02 AA BB CC` data-sector marker can never
   actually be detected** — the `0xAA` byte gets consumed and discarded by the `0x02`/
   `0xA5` check before the data-sector check ever sees it; the block gets reclassified
   as an unknown block instead. The data-sector detection code is kept for structural
   fidelity to the source, not because it's reachable. This was **not invented** —
   confirmed by hand-tracing the reference's own control flow, then confirmed again
   empirically by the verification harness.
2. **The header-sector skip reads 2 bytes past a clean 512-byte sector boundary** (508
   bytes via its own skip loop, on top of 2 bytes already consumed as part of the
   initial 6-byte block read that detected the `01 AA BB CC` marker — 514 bytes total
   for what's nominally a 512-byte sector).

Both are exactly what the reference implementation does. If real-file testing later
shows either one is actually wrong (e.g. the reference tool itself had a bug nobody
noticed because it didn't affect that tool's own output), fixing it is a two-line change
inside `SdLogExtractor::extract()` — the rest of the architecture doesn't change.

## What `SdLogExtractor` does NOT do

It does not decode DataPoint or ServicePoint content (temperature, humidity, timing) at
all. Cross-checking the reference C#'s classification —
`(b>>4)==1` → DataPoint, `(b>>4)==2||3` → ServicePoint — against
`Protocol102::parseLogs()`/`Protocol212::parseLogs()`'s existing flag-based block loop
(`flags=data[i]>>4; skip if flag2||flag3; process if flag1`) showed they're **already
exactly equivalent**, and further checking `Protocol102::parseLogs()`'s bit-level
temperature/humidity extraction against `FilePoint.cs`'s `DataPoint` constructor
confirmed those are bit-identical too (traced the `TExternal` field through both: C#'s
`data[1] | ((data[0]&0b111)<<8)` and Qt's MSB-first-bitstream `selectBits(data, 5, 11)`
land on exactly the same 11 bits). So `SdLogExtractor` only strips SD-specific
*container* framing and hands the resulting clean block stream to the unmodified
`parseLogs()` for value decoding — see "Timestamp fix" below for why *timing* is
different.

## Timestamp fix: SD data doesn't use parseLogs()'s timing model at all

**The bug**: SD-imported logs all landed on 2015-01-01 — the earliest date the
day-counter can represent.

**Root cause**: the original implementation assumed `parseLogs()`'s own timing (a
16-bit `DaysAfter2015` + 11-bit `Minutes` header read once at byte offset 21, then +60
seconds per subsequent DataPoint) would work for SD data too, and fed it a buffer with
the `01 AA BB CC` header sector's payload prepended, guessing that sector carried this
same header. That guess was wrong, confirmed once the full reference source
(`FilePoint.cs`, initially missing — only `Form1.cs` had been provided) became
available: SD data uses a **completely different timing scheme**. There is no single
header. Instead, `ServicePoint` blocks are scattered throughout the file, each one
carrying its own `DaysSince2015` + `MinuteInDay` timestamp
(`ServicePoint`'s constructor: `MinuteInDay = data[5] | ((data[4]&0b111)<<8);
DaySince2015 = (data[4]>>3) | (data[3]<<5) | ((data[2]&0b111)<<11);`), and every
`DataPoint` is timed as *(nearest preceding ServicePoint's time) + (its 0-based position
since that ServicePoint) minutes* — resetting at each new ServicePoint
(`DataPoint.SetDateTime(ServicePoint sp, int n) { Time = sp.Time.AddMinutes(n); }`,
`dataPointCounter` reset to 0 on every ServicePoint in `Form1.cs`'s main loop). The old
"prepend the header sector" buffer just meant `parseLogs()`'s offset-21 read landed on
ordinary block content, decoded a `DaysAfter2015` of 0, and `baseDate.addDays(0)` is
exactly 2015-01-01 — which is exactly the observed symptom.

**The fix**: `SdTimestampResolver` (`src/services/serial/sdtimestampresolver.{h,cpp}`)
is a small, separately-testable class that walks the same clean block stream
`SdLogExtractor` produces and computes the correct ServicePoint-anchored timestamp for
every DataPoint, ported directly from `FilePoint.cs`'s bit layout. `SDManager::
onExtracted()` still calls the unmodified `parseLogs()` for value decoding (confirmed
correct above) but now **overwrites** its timestamps with `SdTimestampResolver`'s
output, matched up by position — both walk the same buffer with the same DataPoint
classification rule, so `resolved[k]` corresponds to `parseLogs()`'s `batch[k]`.
DataPoints that appear before any ServicePoint in the file (no anchor exists yet) are
**dropped from the batch** rather than given a fabricated timestamp — this can only
happen for whatever's at the very start of a file, before any ServicePoint has ever
been logged, since every subsequent DataPoint has some preceding anchor by construction.
The header-sector-payload capture in `SdLogExtractor` was left in place (harmless,
possibly useful for future diagnostics) but is no longer used for timing anywhere —
its actual purpose remains unknown, matching the reference tool's own treatment of it
(skipped, never interpreted).

Verified with a synthetic block stream covering: a DataPoint before any ServicePoint
(→ correctly marked invalid and dropped), a ServicePoint with a hand-computed day/minute
encoding followed by three DataPoints (→ anchor + 0/1/2 minutes, exact match), and a
second ServicePoint with a different encoding and nibble value (3 instead of 2, to
confirm both ServicePoint nibbles decode identically) followed by two more DataPoints
(→ confirms the per-ServicePoint counter reset). All six expected entries matched
exactly.

## Architecture

```
SDManager (main thread, QML singleton)
    │  readFile(path, modelType)
    ▼
SDReaderWorker (own QThread) ── QFile::readAll() ── SdLogExtractor::extract()
    │  extracted(fileSize, header, blockStream, unknownCount)  [queued to main thread]
    ▼
SDManager::onExtracted()
    │  parseLogs(blockStream, interval) on a throwaway Protocol102/Protocol212
    │  → correct values, wrong (parseLogs-native) timestamps
    │  SdTimestampResolver::resolve(blockStream)
    │  → correct ServicePoint-anchored timestamps, same order as parseLogs()'s output
    │  zip the two together by position, dropping points with no ServicePoint anchor
    ▼
logDataReady(ProcessedLogBatch)  ──  wired in ApplicationContext exactly like
                                     SerialManager::logDataReady already is
    ▼
LogRepository::setLogData(...)   [same pipeline, same call, different source]
```

Design decisions, and why:

- **No shared abstraction with `SerialTransport`/`SerialManager`.** Serial I/O is an
  async multi-command exchange with timeouts; SD reading is one synchronous whole-file
  read. Forcing them behind a common interface would fit neither well. The only piece
  that's genuinely shared — `AbstractSerialProtocol::parseLogs()` — was already reusable
  as-is (it just takes a `QByteArray` + `int`, doesn't care about the source), so no new
  interface was introduced for it either.
- **`SdLogExtractor`** is a plain class (not a `QObject`), pure logic, independently
  testable — see "Verification" below. It knows nothing about threading, Qt signals, or
  device protocols.
- **`SDReaderWorker`** (`QObject`, owns the file I/O) lives on its own `QThread`, created
  and owned entirely inside `SDManager` — mirrors `ApplicationContext`'s serial-thread
  ownership pattern, but self-contained rather than requiring `ApplicationContext` to
  manage yet another thread's lifecycle directly. Cleanup mirrors
  `ApplicationContext::~ApplicationContext()`'s handling of `SerialManager`: `quit()` +
  `wait()` then an explicit `delete`, not `deleteLater()`.
- **`SDManager`** (`QObject`, main thread, `QML_SINGLETON`) is the only new class exposed
  to QML — nothing calls it yet (no file-picker UI exists), but it's registered and
  ready the same way `Si3kTableGateway`/`DeviceStatus` were before their QML call sites
  existed.
- **Model gating**: `AbstractSerialProtocol::supportsSdCard()`, default `false`,
  overridden `true` only in `Protocol102`/`Protocol212` — same idiom as the existing
  `supportsControlFlags()`/`supportsControlRanges()`, not a new pattern. `ProtocolSi3k`
  wasn't touched (the base default covers it).
- **Old, dead prior attempt removed.** `src/services/storage/sdreader.{h,cpp}` (already
  excluded from the build, referenced the now-deleted `UnifiedInfoStorage`) duplicated
  DataPoint bit-decoding instead of reusing `parseLogs()` — exactly the "second parser"
  shape this implementation avoids. Deleted outright rather than patched. Its one
  reusable piece — SD volume/file discovery via `QStorageInfo::mountedVolumes()` — was
  carried forward into `SDManager::findDefaultDataFile()`, since that's pure filesystem
  lookup with no device-data interpretation in it at all.
## Verification

No real SD dump file exists in this environment, so **end-to-end testing against
genuine hardware output was not possible** — say so plainly rather than implying it was.

What *was* verified: a standalone harness (compiled outside the project, not committed
— this project has no existing C++ test infrastructure to hang a permanent test off of)
constructed a synthetic file covering every branch — the 512-byte skip, a header sector
with a recognizable byte pattern, `02 A5`/`03 A5` special blocks, DataPoint and both
ServicePoint nibble variants, a genuine unclassified block, a literal `02 AA BB CC`
sequence (to test the unreachability claim empirically, not just by inspection), and a
long zero run past the 1024-iteration threshold with un-reachable trailing bytes after
it. All of it matched hand-traced expected output exactly:
- Header sector payload: exact byte match (510 bytes, confirming the 2-byte-over-read).
- Block stream: exact byte match, correct order, DataPoint and both ServicePoint
  variants all passed through untouched.
- The literal `02 AA BB CC` sequence was reclassified as an unknown block rather than
  detected as a data sector — confirms the unreachability finding above empirically,
  not just by code inspection.
- Extraction stopped cleanly at the zero run; the trailing bytes placed after it never
  leaked into the output.

A second standalone harness verified `SdTimestampResolver` separately: a synthetic
block stream with a DataPoint before any ServicePoint (correctly dropped), a
ServicePoint with a hand-computed `DaysSince2015`/`MinuteInDay` encoding followed by
three DataPoints (correctly anchored at +0/+1/+2 minutes), and a second ServicePoint
(nibble 3 this time, to confirm both ServicePoint nibbles decode identically) followed
by two more DataPoints (confirms the per-ServicePoint counter reset). All six expected
entries matched exactly, including the computed epoch-seconds values.

## Not yet done

- **Validate against a real SD dump file.** Everything above is verified by tracing the
  reference source and by synthetic tests, not against genuine hardware output — that's
  the one gap only a real file can close. Confidence is much higher now than before the
  timestamp fix (the fix came from getting the *actual* algorithm, not a guess), but
  "verified against real data" still isn't a claim that can honestly be made yet.
- No QML file-picker — `SDCardPage.qml` auto-discovers the SD volume only; a real
  file-picker for offline imports (no device connected) is future work.
- No automated test suite entry — this project doesn't have one yet (predates
  `tests/` being added elsewhere in the project); both verification harnesses above
  were one-off, not committed anywhere.
