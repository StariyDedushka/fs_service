# SD card log reading (102/212)

Status: implemented and self-verified against a hand-constructed synthetic file (see
"Verification" below). **Not yet verified against a real SD dump** — the one thing that
needs that is flagged explicitly below, and nothing else in this feature should need
re-architecting once it is.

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
exactly equivalent**. `parseLogs()` already does this exact classification internally on
a stream of 6-byte blocks — so `SdLogExtractor` only strips SD-specific *container*
framing (the 512-byte lead-in, `02`/`03 A5` special blocks, sector markers, trailing
zero padding) and hands the resulting clean DataPoint/ServicePoint block stream straight
to the same, completely unmodified `parseLogs()` the serial path already uses. This is
also why `dataPointCounter`/`lastServicePoint`/`SetDateTime` from the C# reference
(which the provided source calls but whose class body wasn't given) were not ported —
they were only inputs to a per-point timestamp method that has no equivalent effect here,
since `parseLogs()` derives all its output timestamps its own way.

## The one open question: where does `parseLogs()`'s header come from?

`parseLogs()` reads a 16-bit `DaysAfter2015` + 11-bit `Minutes` bitfield at a fixed byte
offset (21) from the very start of whatever buffer it's given, to establish the batch's
base timestamp. For the serial path this works because the device's raw log response
already begins with this header inline. The C# reference has **no equivalent step** —
its own timestamp derivation is entirely different (ServicePoint-anchored, via a
`SetDateTime` method never shown), so it never needed to locate or interpret one.

`SDManager::onExtracted()` currently **infers** that the `01 AA BB CC` header sector's
payload — which the C# reference skips over without ever inspecting — carries this same
Days/Minutes header, and prepends it to the block stream before calling `parseLogs()`.
This is a reasoned guess (same firmware, same underlying concept of "when did this
batch's clock start"), not a confirmed fact. If wrong, the practical failure mode is
bounded: log point *values* (temperature/humidity) still decode correctly since those
don't depend on this header at all — only the *timestamps* would be off, in an easily
spottable way (e.g. all landing on the same wrong date). **This is the one thing that
genuinely needs a real SD dump file to validate** — see "Not yet done" below.

## Architecture

```
SDManager (main thread, QML singleton)
    │  readFile(path, modelType)
    ▼
SDReaderWorker (own QThread) ── QFile::readAll() ── SdLogExtractor::extract()
    │  extracted(header, blockStream, unknownCount)   [queued back to main thread]
    ▼
SDManager::onExtracted()
    │  constructs a throwaway Protocol102/Protocol212, calls its (unmodified)
    │  parseLogs(header + blockStream, interval)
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
- **No UI was built.** The task as given was backend-only; `SDManager::readFile(path,
  model)` is ready for a future file-picker/import flow to call, but no QML page/button
  exists yet.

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

## Not yet done

- **Validate against a real SD dump file** — specifically, confirm or correct the header
  sector inference above. This is the one item that could require a real code change
  (in `SDManager::onExtracted()` only) rather than just confirmation.
- No QML/UI file-picker or import flow — out of scope for this pass, `SDManager` is
  ready for one to be built against.
- No automated test suite entry — this project doesn't have one yet; the verification
  above was a one-off harness, not committed anywhere.
