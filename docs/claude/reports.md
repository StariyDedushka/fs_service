# Reports / PDF architecture — current state

Living reference for `src/services/reports/`, describing the system as it exists today
(post the 102/212 standard-report work). For a historical pattern-analysis of the
pre-rename architecture (`StorageExportAdapter`/`UnifiedInfoStorage`), see
`reports-architecture.md` — that doc is a frozen snapshot, not current.

## Data flow: device or SD card → one shared pipeline

```
SerialManager::logDataReady ──┐
                               ├─→ LogRepository::setLogData() ─→ ExportDataAggregator
SDManager::logDataReady ──────┘         (single shared dataset)         │
                                                                          ▼
                                                              IExportDataProvider
                                                                          │
                                                    ┌─────────────────────┼─────────────────────┐
                                                    ▼                     ▼                      ▼
                                          ExportTable102/212/Si3k   PdfExporter102/212      PdfExporterSi3k
```

`LogRepository` has no concept of where its data came from — both `SerialManager` and
`SDManager` feed it through the identical `setLogData(...)` call
(`ApplicationContext::initConnections()`). `ExportDataAggregator` composes
`DeviceStatus` (identity/state/control ranges) + `LogRepository` (log data/statistics)
+ `ReportMetadata` (user-entered fields) into the single `IExportDataProvider` every
exporter consumes — this was already fully source-agnostic before this task; nothing
in that chain changed.

**Gap that did need fixing:** `ExportManager::setActiveTable/setActivePdf` was wired
only off `SerialProtocolDispatcher::deviceFound` — SD-only sessions (no live device
connected) left `m_activePdf`/`m_activeTable` null and `generatePdf()` failed outright.
`ApplicationContext::initConnections()` now also wires this off `SDManager::
logDataReady`, using `SDManager::lastModelType()` (the model the user picked in
`SDCardPage.qml`'s combo box, cached since `readFile()`). `DeviceStatus::
setModelFromSdRead()` similarly fills in `modelDevice` for SD-only sessions (no-ops
while a device is actually connected, so it never clobbers real live identity). SD data
carries no serial number anywhere (confirmed — `SdExtractionResult`'s header payload is
uninterpreted raw bytes) — `getSn()` stays blank for pure-SD sessions rather than
inventing one.

## `ReportMetadata` — manually-entered report fields

`src/services/storage/reportmetadata.h`, non-persisted, QML-editable
(`ChartsPage.qml`'s `controlArea`):
- `company`, `location`, `responsible` — pre-existing.
- `nextCalibrationDate` — new. No "next due" computation exists anywhere in the app
  (only `LogRepository::getLastInspectionDateString()`, which is the *last* recorded
  inspection, a different concept) — manual entry, matches the sample PDF's blank `-`.
- `isExternalSensor` — new. No existing state represented "which sensor a report is
  about" (`DevicePage.qml`'s/`DisplayScreen.qml`'s Внутренний/Внешний toggles are
  local display-only state, no backing model). Drives: the header's √ mark, which
  `LogPoint` fields (`tempCIn`/`humidityIn` vs `tempCOut`/`humidityOut`) feed the PDF
  charts, and the `external` flag passed through the stats getters below.

## Sensor-aware statistics (`external` parameter)

`LogProcessor`'s eight `calculate*Temperature/Humidity` methods, `LogRepository`'s
matching getters, and `IExportDataProvider`/`ExportDataAggregator`'s matching methods
all gained a `bool external = false` parameter selecting the external-sensor columns.
Every pre-existing call site (including all of `PdfExporterSi3k`, untouched by this
task) keeps calling with zero arguments, so the default `false` preserves their exact
prior behavior — this was verified by grep before landing the change. Only the new
`AbstractPdfExporter::drawStandardReport()` passes `getIsExternalSensor()` through
explicitly.

Also fixed in passing: `IExportDataProvider` never exposed `LogRepository::
getUnderHumidTimeString()`/`getOverHumidTimeString()`, so `PdfExporter212`'s old code
reused the wrong getters for those two rows (a real pre-existing bug, not a new
computation) — both are now properly delegated through.

## `AbstractPdfExporter::drawStandardReport()` — the shared 102/212 report body

`PdfExporter102::createPdf()` and `PdfExporter212::createPdf()` are now both one-line
calls to this protected method (`abstractpdfexporter.cpp`). Satisfies "Report(102) ==
Report(212) for now" through actual code sharing, not duplication — either can stop
delegating and grow its own body the day they diverge, with no rewrite required
elsewhere (`AbstractPdfExporter`'s virtual-dispatch shape already supports it).

Draws with `QPainter`+`QPdfWriter` (the established, only-live drawing technology for
102/212/Si3k — no `QTextDocument`/HTML path is live anywhere in this library).
**Landscape A4** (portrait couldn't fit the report without a stats page pushing to
page 2, and the stats page itself was cut for these two devices entirely, see below).
Body, top to bottom:
- Header: Местоположение изделия / Организация / Ответственное лицо, each centered
  within its own third of the page width ("evenly spread").
- Device identity block (left) + signature (right): Изделие (model), Датчик
  (internal/external checkbox — checked box filled with the accent color, driven by
  `getIsExternalSensor()`), Серийный №, Следующая поверка. Matches the sample PDF's
  device-info block; briefly removed for a simpler look, then restored per user
  request once they compared the rendered output against the sample again. The
  checkbox pair's spacing is computed from each group's actual rendered width (label
  + checkbox + text) rather than a fixed offset — the fixed-offset version overlapped
  the two labels for some font-metric combinations. The signature line sits well below
  its "Подпись" label (~130px gap, not the original ~30px) — enough blank space to
  actually sign in by hand, not just a label-sized notch. General vertical spacing
  throughout the header/device-block/title region was widened the same way, per
  explicit user feedback ("almost no space to sign") — the header row's own position
  is unchanged, everything below it just has more room now.
- Title + period, word-wrapped and height-measured before drawing (a fixed-height box
  could clip a long date range — this is what "invisible borders" cutting off the
  title looked like to the user on the first real-data test).
- Temperature chart (fixed −40..70°C) **above** humidity chart (fixed 0..100%),
  matching the sample's stacked layout — each scaled to fit an even half of the
  remaining page height (not to full page width), so both fit on one page in
  landscape without a stats section to push onto a second. The gray card behind each
  image hugs the scaled image's own width rather than always spanning the full page,
  so a chart that ends up narrower than the page doesn't leave a wide empty gutter.
  `ChartExportView.qml`'s capture surface is deliberately wide/short (1600×340, not
  the interactive chart's more square aspect) so the captured image's *native* aspect
  ratio already suits this stacked-and-compressed layout instead of fighting it.
- К.В./К.Н. legend footnote.
- **No statistics section** — explicitly removed for 102/212 per user request ("they
  shouldn't have it at all"); `getIsExternalSensor()`/the `external` stat-getter
  parameter are still used (they pick which `LogPoint` columns feed the chart images
  themselves, via `ExportManager::buildChartSeries()`), just no longer rendered as a
  table of numbers in the PDF body.

Verified by rendering an actual PDF from a synthetic `IExportDataProvider` (a
temporary, since-removed `tools/pdftest/` CMake target linked directly against the
`reports` library) and visually inspecting it — real hardware/SD data still wasn't
available in this environment, but this caught real layout bugs (the checkbox overlap,
and the chart-image aspect-ratio mismatch above) before the user had to test again.

Colors are a hardcoded copy of `AppTheme.qml`'s palette (C++ can't reach the QML
singleton) — keep in sync manually if that palette changes.

`AbstractPdfExporter::setChartImages(QImage temperature, QImage humidity)` is called
by `ExportManager::generatePdf()` before `createPdf()` — see `chart-export.md` for how
those images are produced.

`PdfExporterSi3k` is entirely untouched — it has its own separate, working report
(confirmed correct, not derived from the sample PDF used for this task) and its own
chart.png-based image path, out of scope here.

## 102 vs 212 vs Si3k support matrix

| | Report body | Orientation | Chart images | Stats section | Table page | Inspections page |
|---|---|---|---|---|---|---|
| 212 | `drawStandardReport()` (shared) | landscape | on-demand capture (`ChartExportBridge`) | none (removed) | not built | not built |
| 102 | `drawStandardReport()` (shared) | landscape | on-demand capture (`ChartExportBridge`) | none (removed) | not built | not built |
| Si3k | own, unchanged | portrait | passive `chart.png` (unchanged) | own, unchanged | `drawTablePage()` (unchanged) | `drawInspectionsPage()` (unchanged) |

## `ExportTable102`/`ExportTable212` — reused-instance reset bug (xlsx)

Both hold a `QXlsx::Document` member and a `uint m_row` row cursor across calls (the
exporter instances are constructed once and live for the app's lifetime, registered in
`ApplicationContext::initExportManager()`). The old code reset `m_row = 0` at the end
of `generateTable()` instead of `1` — QXlsx rows are 1-indexed, so the *second*
generation in a session crashed immediately with `ASSERT failure in checkDimensions:
"row should start from 1 instead of 0"`. Fixed by resetting at the **start** of each
call instead: `m_row = 1` plus a fresh `QXlsx::Document` (rebuilt via
`std::make_unique` — `Document` is `Q_DISABLE_COPY` and has no `clear()`/`reset()`, so
`m_xlsx` is now a `std::unique_ptr<QXlsx::Document>` rather than a value member). The
fresh document also fixes a second, non-crashing bug: without it, a second run with
*fewer* rows than the first would leave stale trailing rows from the longer run.

## 2026-09-29 customer round: journal, period, save path, auto-open

- **Journal rule** (`AbstractPdfExporter::drawJournalReport`): matches the reference
  tool exactly -- split each day at 12:00, before noon -> 08:00 row, from noon ->
  20:00 row, cell = arithmetic mean of that half, "-" when the half has no entries.
  The previous nearest-point-to-08:00/20:00 guess put a 12:30-14:05 session into the
  08:00 row.
- **Report period** in title/table headers is the slider-cut range
  (`getLogCutStartTimeString`/`End`), not the full log -- header, axes and table now
  agree.
- **Filenames**: 212 gets an `_in`/`_out` suffix (reference tool naming) so internal
  and external reports no longer overwrite each other.
- **Opening**: one "�������������" click now opens all three produced files -- chart
  PDF, journal PDF and xlsx -- not just the chart.
- **Save path**: `Settings.reportDirectory` (chosen on first launch, changeable in the
  report settings) instead of a `reports` folder next to the installed program.
- **Verification date**: read-only from the device (EEPROM flag 0x4D + BCD date
  0x12..0x15); reports print date + 2 years as "��������� �������". The manual field
  remains only as an SD-card fallback.

## Tests

The journal rule is covered by `tests/reports/test_journal_aggregator.cpp` (noon
split, mean per half, empty half blank, 12:30-14:05 -> 20:00 row, external
columns, days without entries skipped).
`tests/reports/test_report_tables.cpp` generates real xlsx files with a fake
provider and asserts the 102 humidity column (R3), 212 disabled-range dashes (R13)
and the _in/_out file-name suffix (R14); the naming helper itself lives in
`reportnaming.h/.cpp`.