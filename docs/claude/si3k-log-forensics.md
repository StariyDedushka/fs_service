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

## Root cause 3 — report said "НОРМА" while overheating

`PdfExporterSi3k` printed the final result solely from
`TableModelViolations::hasCriticalViolation()`, which reads per-slot counters. On a
fresh download those counters are empty, so a night with **ПЕРЕГРЕВ 10 ч 56 мин**
still ended with "НОРМА". Fix: `IExportDataProvider::getViolationMinutes()` and the
report result is now `getIsCriticalViolation() || getViolationMinutes() > 0`.

## Tests

`tests/serial/test_si3k_log_parse.cpp`:
- synthetic payload containing `0x3B` inside a record is not truncated;
- timestamps advance by `amount`;
- optional real capture (`FS_SERVICE_SI3K_LOG_FILE` + `FS_SERVICE_SI3K_TS_FILE`)
  asserts 158 records, start 01:38, report data ends at the device's 12:42, and
  `getViolationMinutes() > 0` for the device's 2..25 °C norm range.

Live verification (1.3.3/1.3.6, real device):
`SI3K log: 316 data bytes, 158 records, 332 points, interval 2 min,
13.11.2026 01:38 - 13.11.2026 12:42 (device end 13.11.2026 12:42)`;
the report table has 331 rows and the chart covers the whole night.
