# SI-3K log: 42 minutes of "2016" instead of a full night

## Symptom (13.11.2026)

A СИ-3К that recorded all night produced only **21 points, 26.09.2016 00:00–00:42**
in the chart/journal. The device date/time read correctly (13.11.2026), so the
problem was in interpreting the downloaded log, not in the device clock.

## Evidence from the device itself (direct COM3 probe)

- full log payload: **316 bytes**;
- byte `0x3B` (`';'`) occurs **inside** the binary payload at offsets 43 and 55;
- EEPROM log-timestamp bytes (8): `35 6d bc c1 35 6d bd 4c`
  → start **13.11.2026 01:38**, end **13.11.2026 12:42**;
- 158 records with `amount` (mostly 2) = **332 measurements**, 2-minute interval
  → exactly the 11-hour night.

## Root cause 1 — the `;` separator was searched inside binary data

`SerialManager::readLogs()` builds `logBytes + ';' + 8 timestamp bytes`, but
`ProtocolSi3k::decodeLogOffset()` used `raw.indexOf(';')`. The first `0x3B` inside
the temperature stream cut the 316-byte log down to 42 bytes (=21 records), and the
"date" was decoded from bytes that were never the timestamp → 2016-09-26.

Fix: the separator position is known (`size - 1 - getLogTimestampEepromLength()`);
validate `raw.at(sepIdx) == ';'` and split there. No searching.

## Root cause 2 — timestamps ignored the record's `amount`

Each SI-3K record represents `amount` measurements (repeated/interpolated values).
`timestamp = start + i*interval` overlapped every run with the next record and
compressed 11 hours into ~5. Fix: a running cursor advanced by
`amount * measureInterval` per record. `LogProcessor::decompressLogs()` then expands
each record's `amount` points at the same interval.

Result on the captured data: **316 bytes → 158 records → 332 points,
13.11.2026 01:38–12:42**, matching the device's own end time.

## Root cause 3 — the verdict was not table-driven / could be "НОРМА" by accident

The SI-3K verdict is defined by the **dynamic tolerance table stored in the device**:
for each temperature range it defines `allowedDuration` and a type — one-off
(`violationMinutes`) or cumulative (`totalMinutes`). A short excursion is still
"НОРМА"; only exceeding the table's allowance is "НАРУШЕНИЕ".

`PdfExporterSi3k` already asked `TableModelViolations::hasCriticalViolation()`, which
implements exactly that comparison — but on a fresh download the table and counters
were not read, so the model was empty and the report printed "НОРМА" by default.

Fix:
- the report now checks `getViolationDataReady()` (device table loaded AND counters
  present). If not, it prints **"НЕТ ДАННЫХ"** — never a fabricated verdict;
- when ready, the result is `getIsCriticalViolation()`, i.e. the table comparison
  (`allowedDuration` vs one-off/cumulative counter);
- `MainPage.qml` preloads the range table and violation counters on `onDeviceFound`;
- an earlier attempt to use "any raw excursion > 0" was explicitly rejected by the
  customer and is not used: raw minutes are diagnostics only.

## Counter read + UI feedback (13.11.2026, live)

The range table read worked, but the violation counters never did:
`readViolationCounters()` sent all 12 EEPROM commands concatenated in one request and
`parseViolationCounters()` used `getRangeTableCount()` (15 display rows) instead of
6 data ranges — the response was rejected as "insufficient data" (and a 15-iteration
loop would have overflowed the fixed `violations[6]` arrays). The UI then showed
"no violations" even though nothing had been read.

Fixed:
- 12 counter bytes are read **one by one** (same pattern as the range table), then the
  total-time command returns 12 bytes;
- parsing uses exactly 6 ranges; empty/garbage results emit `violationCountersReadFailed`;
- handler/gateway now emit `rangeTableReadStarted/Finished/Failed`;
- `MainPage.qml` shows a spinner overlay over the table while reading and
  "Таблица прочитана (15 строк)" on success, red "Не удалось прочитать таблицу" on
  failure. This also covers the automatic preload on connect.

Live result (13.11.2026, СИ-3К №001919): table
`120 / 50 / 2880 / 1200 / 600 / 60` minutes, counters
`violations 0,0,658,658,624,0`, totals `0,0,0,34,624,0`. The cumulative range with a
600-minute allowance has 624 minutes → 24 minutes over, so the table-driven report
says **НАРУШЕНИЕ** (not "any excursion", and not an invented НОРМА).

## Tests

`tests/serial/test_si3k_log_parse.cpp` (real sample, mandatory):
- synthetic payload containing `0x3B` inside a record is not truncated;
- timestamps advance by `amount`;
- real raw counter bytes parse into 16 model rows (6 ranges, 624/624 in the
  cumulative 600-minute range);
- committed capture asserts 158 records, start 01:38, report data ends 12:40,
  temp 24.5…32.6 °C, 656 raw minutes outside 2..25 °C and 332 xlsx rows.

`tests/core/test_violation_table.cpp`:
- one-off range: violationMinutes <= allowedDuration → no critical; > → critical;
- cumulative range compares totalMinutes, not the one-off counter;
- an unread/default preset table is **not** a verdict (`hasViolationData()` false).

Live verification (1.4.0, real device):
`SI3K log: 316 data bytes, 158 records, 332 points, interval 2 min,
13.11.2026 01:38 - 13.11.2026 12:42 (device end 13.11.2026 12:42)`;
table read shows "Таблица прочитана (15 строк)", counters read 16 entries, and the
report's table-driven verdict is НАРУШЕНИЕ (624 > 600 min in one cumulative range).
