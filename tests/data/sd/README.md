# SD card sample (FARMSIBSD)

Real `TH_Data.bin` copied from a FARMSIBSD card. It contains data from two devices,
which is exactly the multi-device case the SD parser must split correctly:

- 102 №000036 — 8 blocks;
- 212 №000022 — 3 blocks (18.05, 16.08 and 18–19.08.2026).

`expected.json` records the file SHA-256 and the verified per-device facts. The
regression test parses every block header, splits per device, reads the 16.08 block
through `SDManager`, and generates a 212 xlsx from that real data (12 rows,
15:43–15:54, 26.1…24.9 °C).
