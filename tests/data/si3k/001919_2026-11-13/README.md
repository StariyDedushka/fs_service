# SI-3K sample 001919, 13.11.2026

Real night recording from a СИ-3К (serial 001919) on COM3, captured 13.11.2026
12:41 local time while testing the log-download fix.

- `log.bin` — 316 bytes returned by command 56. It contains `0x3B` (`';'`) bytes at
  offsets 43 and 55 *inside* temperature records; searching for the separator inside
  this binary payload used to truncate the log to 42 bytes / 21 records.
- `timestamp.bin` — 8 bytes read from EEPROM starting at address 8:
  `35 6d bc c1 35 6d bd 4c` → start **13.11.2026 01:38**, end **13.11.2026 12:42**.
- `expected.json` — verified interpretation and the values the regression test
  enforces.

Expected: 158 records, 332 expanded points, 2-minute interval, temp 24.5…32.6 °C,
report table 332 rows 01:38–12:40, 656 raw minutes outside the 2…25 °C norm — this is a data metric, NOT the report verdict. The verdict follows the device's dynamic tolerance table (allowed minutes per range, one-off/cumulative); the app prints «НЕТ ДАННЫХ» until that table and the counters are read.

The test also runs the real `ExportTableSi3k` over this data and checks the xlsx.
