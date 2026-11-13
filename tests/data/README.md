# Real-device regression samples

These files are **real captures from physical devices**, not synthetic fixtures. They
are committed so every build/deploy can run the application's parsers and report
pipeline against actual device bytes without hardware attached.

Policy:

- `ctest` is a **release gate** (see `deploy/windows/build_installer.ps1`); the tests
  below are labelled `realdata`.
- The tests **fail** if a sample or its manifest is missing — they never `QSKIP`
  because the hardware is unplugged. This is what prevents shipping a release that
  only works on synthetic input.
- When a new device/firmware is tested, add its capture under a new folder with an
  `expected.json` describing the verified result (see the folders below).

Layout:

```
tests/data/
  si3k/001919_2026-11-13/   log.bin + timestamp.bin + expected.json
  sd/                       TH_Data.bin + expected.json
```

Capture tools:

- `tools/capture_si3k.py` — reads a real SI-3K log and its EEPROM timestamp bytes
  over a COM port (requires `pyserial`, app closed).
- `tools/capture_sd.ps1` — copies `TH_Data.bin` from a mounted FARMSIBSD card.

Adding a sample:

1. capture the raw bytes and the verified interpretation (dates, counts, values);
2. put them under `tests/data/<device>/<serial>_<date>/`;
3. add `expected.json` with the assertions the test should enforce;
4. extend the matching test (or add a new one) and label it `realdata`.
