# FS Service — Architecture

Qt 6.11 / Qt Quick (QML) desktop app for downloading/parsing data from 102, 212 and SI-3K
TMFC (temperature/humidity logger) devices over serial, and generating PDF/XLSX reports.
CMake build, C++17-ish, static libraries `utils`, `storage`, `serial`, `reports`
(→ INTERFACE lib `services`), `core`, `ui`, all linked into the `fs_service` executable.

## Module layout

```
src/
  core/
    main.cpp                       — entry point
    application/                   — ApplicationContext, Settings, DaemonCore (unused)
    viewmodels/                    — QAbstractTableModel view-models for QML
  services/
    serial/                        — serial protocol handling (102/212/si3k)
    reports/                       — PDF + XLSX export
    storage/                       — UnifiedInfoStorage, LogProcessor
  ui/
    qml/                           — all QML pages/components
    charts/                        — HTML/JS chart.js assets rendered via QtWebEngineQuick
    shaders/                       — .frag.qsb compiled shader (recolor-filter)
  utils/                           — Logger (spdlog wrapper), data_structures.h
```

Root `CMakeLists.txt`: `qt_add_executable(fs_service src/core/main.cpp)`, links
`PRIVATE services core utils ui`. Also `FetchContent`s spdlog v1.15.0 and QXlsx v1.5.0.
`configure_file(FS_Service.ini …)` copies a **legacy** ini file (old Delphi/VCL-style app
settings, unrelated to the current `Settings` class) next to the binary — mostly dead
config carried over from a previous version of the app; not read by any current C++ code.

### Per-library CMakeLists (target name → Qt/3rd-party deps)

| Dir | Target | PUBLIC/PRIVATE deps |
|---|---|---|
| `src/core` | `core` (STATIC) | PUBLIC `Qt6::Core Qt6::Qml`; PRIVATE `services utils` |
| `src/services` | `services` (INTERFACE) | INTERFACE `serial storage reports` |
| `src/services/serial` | `serial` (STATIC) | PUBLIC `Qt6::SerialPort`; PRIVATE `storage utils` |
| `src/services/reports` | `reports` (STATIC) | PUBLIC `Qt6::PrintSupport Qt6::Gui libQXlsx.a`; PRIVATE `utils storage serial` |
| `src/services/storage` | `storage` (STATIC) | PRIVATE `Qt6::Core Qt6::Qml Qt6::Sql utils` |
| `src/ui` | `ui` (STATIC, qt_add_qml_module URI `fs_service.UI`) | PUBLIC `uiplugin Qt6::WebEngineQuick Qt6::WebChannel Qt6::Multimedia`; PRIVATE `Qt6::Quick` |
| `src/utils` | `utils` | PUBLIC `Qt6::Core Qt::Qml spdlog_static` |

Root `find_package(Qt6 6.11 REQUIRED COMPONENTS Quick Qml Core PrintSupport SerialPort Gui
WebEngineQuick Multimedia WebChannel Sql GuiPrivate)`.

Note: `src/core/CMakeLists.txt` explicitly **comments out**
`application/daemoncore.cpp/.h` — `DaemonCore` is not compiled into the app at all (see below).
Similarly `src/services/reports/CMakeLists.txt` does **not** list `exportdispatcher.cpp/.h`
even though the files exist on disk — `ExportDispatcher` is dead/orphaned code, superseded
by `ExportManager`.

## Boot sequence — `src/core/main.cpp`

1. Creates `logs/` dir, `QtWebEngineQuick::initialize()` (WebEngine is used only to host
   Chart.js inside `ChartsPage.qml` for rendering charts).
2. `QApplication`, org/app name `fs_corp` / `FS Service`.
3. `QCommandLineParser`: `--report` option (declared, currently unused downstream),
   two **positional** args: `device`, `port`. These are populated when the app is launched
   by an external background daemon that already found a connected device — it passes
   the protocol id (`102`/`212`/`si3k`) and the serial port name as argv.
4. Builds `options["daemonlaunch"] = !deviceType.isEmpty() && !port.isEmpty()`.
5. Constructs `ApplicationContext appContext(nullptr, options)`.
6. `QQmlApplicationEngine engine; appContext.registerContextToQml(engine, appContext);`
7. `QTimer::singleShot(50, …)` delays calling `appContext.parseArguments(args)` until
   after QML has loaded, so that `daemonFoundDevice` signal handlers in QML are already
   connected when the signal fires.
8. `return a.exec();`

`Q_IMPORT_QML_PLUGIN(fs_service_UIPlugin)` statically imports the QML module built by `ui`.

## ApplicationContext (`src/core/application/applicationcontext.h/.cpp`)

`QObject`, `QML_ELEMENT QML_SINGLETON`, exposes `Q_PROPERTY(DataBridge* dataBridge …)`.
The composition root / DI container for the whole app — owns and wires together every
service, view-model and exporter. Registered to QML both as a plain context property
(`appContext`) and (once GUI mode is confirmed) as the `fs_service.Storage` singleton.

Responsibilities:
- Creates `UnifiedInfoStorage`, `DataBridge`, `TableModelIntervals`, `TableModelViolations`.
- `initSettings()` — creates `Settings`.
- `initExportManager()` — creates `StorageExportAdapter` (as `IExportDataProvider`),
  `ExportManager`, registers per-protocol table/PDF exporters (102/212/si3k), creates
  `ExporterSignalProxy` and rewires it whenever the active table/PDF exporter changes.
- `initSerialManager()` — creates `QThread m_serialThread`, moves `SerialManager` and
  `Si3kRangeTableHandler` into it, creates `SerialProtocolDispatcher` (main thread),
  registers the three protocol factories (`registerProtocols()`), starts the thread, and
  **if launched by the daemon with GUI disabled** (`m_nogui`), wires
  `SerialManager::logsReadFinished` → `ExportManager::generatePdf`/`generateTable`
  (gated by `Settings::daemonGenReport`/`daemonGenTable`) and kicks off
  `SerialManager::updateAllData()` immediately. See `existing-settings.md` for the full
  daemon-report feature.
- `initConnections()` — the central signal/slot wiring between serial dispatcher, storage,
  data bridge and table models (device data → storage → DataBridge/UI; preset index →
  table intervals; active-protocol change → export manager's active table/pdf).
- `registerContextToQml()` — sets `cppWebChannel`, `appContext`, `tableIntervals`,
  `tableViolations` as QML context properties and loads `fs_service.UI/Main` — **only when
  not in `m_nogui` mode**. In nogui/daemon mode no QML is loaded at all.
- `initializeQmlTypes()` — registers singletons into custom QML modules:
  `fs_service.Storage` → `DeviceInfo` (UnifiedInfoStorage), `Settings`;
  `fs_service.Services` → `SerialDispatcher`, `Si3kTableManager`, `ExporterProxy`;
  `fs_service.Reports` → `ExportManager`; plus uncreatable namespaces
  `fs_service.Sensors.Sensors` and `fs_service.DeviceStates.DeviceState`.
- `parseArguments(args)` — if both `device`/`port` non-empty, emits
  `daemonFoundDevice(device, port)`, which is connected to
  `SerialProtocolDispatcher::setActiveProtocol` and `::onDeviceFound`.
- `parseOptions(options)` — computes `m_nogui = options["daemonlaunch"] &&
  !m_settings->daemonLaunchGui()`.

Key signal: `void daemonFoundDevice(const QString& device, const QString& port)`.

Owns (parent-child, raw pointers, Qt memory management): `Logger`, `UnifiedInfoStorage`,
`Settings`, `SerialManager`/`Si3kRangeTableHandler` (live in `m_serialThread`, no parent —
manually deleted in dtor after stopping the thread), `SerialProtocolDispatcher`,
`IExportDataProvider`(`StorageExportAdapter`), `ExportManager`, `ExporterSignalProxy`,
`DataBridge`, `TableModelIntervals`, `TableModelViolations`.

## DaemonCore (`src/core/application/daemoncore.h/.cpp`) — **dead code, not compiled**

`src/core/CMakeLists.txt` has both `daemoncore.cpp` and `.h` commented out, and
`ApplicationContext` never includes or instantiates `DaemonCore`. It is *not* the
daemon-interaction logic used by the real app — it is leftover/prototype code.

What it would have done, per its source: `QObject` holding a `QTimer scanTimer` (10s
interval) that calls `scanForDevices()`, which is supposed to call
`factory->getManager("si3k")->auto_search_com_ports()` etc. — but the actual body is
commented out too. `deviceConnected(QString)`/`deviceDisconnected(QString)` slots toggle
a `connected` bool and stop/restart the timer. All of this logic has been superseded by
`SerialProtocolDispatcher::searchWithAllProtocols()` / `connectToDevice()` plus the
external daemon + command-line `device`/`port` args approach used in `main.cpp` today.

**Actual daemon interaction model**: the real background daemon is a *separate
executable/process*, built from this repo's `daemon/` directory (`appfs_service_daemon`)
and shipped in the same installer/RPM. It detects a connected device on its own, then
launches `fs_service <device> <port> --launch-mode daemon` as a subprocess.
`main.cpp`/`ApplicationContext` consume those two positional args to skip device discovery
and jump straight to a connected state (`daemonFoundDevice` signal, see commit
`6af6a43`). Whether the GUI actually shows during that daemon-triggered run is controlled
by `Settings::daemonLaunchGui` (see `existing-settings.md`).

## ViewModels (`src/core/viewmodels/`)

- **`TableModelIntervals`** (`tablemodelintervals.h/.cpp`) — `QAbstractTableModel`,
  `Q_PROPERTY(int count)`. Holds the temperature/duration "control range" table
  (`TableIntervals::RangeTableEntry` rows). Slots: `fillWithPresetValues(int temperature)`,
  `fillFromDeviceData(QVector<RangeTableEntry>)`. Signals: `countChanged()`,
  `modelChanged(QVector<RangeTableEntry>)`. Uses presets from `presets.h`.
- **`TableModelViolations`** (`tablemodelviolations.h/.cpp`) — `QAbstractTableModel` of
  violation counters (time streak/total per interval), takes a `TableModelIntervals*` to
  cross-reference. `fillFromModel(QVector<ViolationCounters>)`.
- **`presets.h`** — header-only. 10 built-in `TableIntervals::RangeTableEntry` preset
  vectors (`m_data_1` … `m_data_10`) covering standard temperature norm ranges (e.g.
  "norm below -18°C", "norm 2–8°C", …), aggregated into `TablePresets::m_allPresets`.
  Selected by `UnifiedInfoStorage::presetIndex` → `TableModelIntervals::fillWithPresetValues`.

## Services layer

### `src/services/serial/` (target `serial`)
- **`SerialManager`** — owns the actual `QSerialPort`, runs in its own `QThread` (moved
  there by `ApplicationContext`). Holds one `std::unique_ptr<AbstractSerialProtocol>`
  (swappable). Public: `initComPort()`, `autoSearchComPorts()`, `manualPortConnect()`,
  `closeSerialPort()`, `requestData(...)`, `sendCommands(...)`. Slots for reading/writing
  every device field (`readLogs`, `readControlRange(s)`, `readDeviceState`,
  `writeDateTime`, `writeAllSettings`, …). Key signals: `deviceFound(type, port)`,
  `logsReadStarted/Finished`, `logDataReady(ProcessedLogBatch)`,
  `controlRangeReadFinished(type, lower, upper)`, `failedToConnect`, `disconnected`.
- **`SerialProtocolDispatcher`** — `QML_ELEMENT QML_SINGLETON` (`fs_service.Services`).
  Wraps `SerialManager`, holds a factory map (`registerProtocolFactory`) so protocol
  objects (`Protocol102`, `Protocol212`, `ProtocolSi3k`) can be swapped at runtime.
  Public slots: `setActiveProtocol(type)`, `searchWithAllProtocols()`,
  `connectToDevice()`, `closeActivePort()`, `downloadData()`, `onDeviceFound(type, port)`.
  Re-exposes most of `SerialManager`'s signals as its own (proxy pattern). Exposes
  `Q_PROPERTY QStringList availableProtocols`, `QString activeProtocol`.
- **`AbstractSerialProtocol`** — interface implemented by `Protocol102`, `Protocol212`,
  `ProtocolSi3k`: command byte building, handshake, date/time encode/decode, device
  state, EEPROM addressing — all device-specific byte-protocol details.
- **`Si3kRangeTableHandler`** — `QML_ELEMENT QML_SINGLETON`, SI-3K-specific: reads/writes
  the on-device range table and violation counters (`readRangeTable`, `writeRangeTable`,
  `readViolationCounters`), signals `rangeTableReadFinished`,
  `violationCountersReadFinished`. Lives in the same thread as `SerialManager`.

### `src/services/reports/` (target `reports`)
See `existing-settings.md` for the full report-generation/settings interaction. Summary
of classes:
- **`IExportDataProvider`** — abstract data source for exporters (log data, device
  metadata, statistics, control ranges, inspections). Implemented by:
- **`StorageExportAdapter`** — adapts `UnifiedInfoStorage` to `IExportDataProvider`.
- **`AbstractExportTable`** (`QML_INTERFACE`) / **`AbstractPdfExporter`** — per-format
  exporter interfaces (`generateTable()` / `createPdf()`), both expose
  `generated()`/`generationError()` signals. `AbstractPdfExporter::openPDF(path)` opens
  the produced file via `QDesktopServices::openUrl`.
- **`ExportTable102/212/Si3k`**, **`PdfExporter102/212/Si3k`** — concrete per-device-type
  exporters, registered under ids `"102"`, `"212"`, `"si3k"`.
- **`ExportManager`** — QML-visible (`fs_service.Reports` singleton `ExportManager`)
  registry + facade: `registerTable/Pdf`, `setActiveTable/Pdf(id)`, `Q_INVOKABLE
  generateTable()/generatePdf()` delegate to whichever exporter is currently active.
- **`ExporterSignalProxy`** (`QML_ELEMENT`) — re-emits `generated()`/`generationError()`
  from whichever exporter is currently active, so QML can bind to one stable object
  (`ExporterProxy` singleton) instead of tracking the active exporter itself.
- **`ExportDispatcher`** (`exportdispatcher.h/.cpp`) — **not built** (absent from
  `CMakeLists.txt`), dead/orphaned alternative registry, superseded by `ExportManager`.
- **`DataBridge`** (`QML_ELEMENT`) — bridges chart data to the QtWebEngine/Chart.js page
  via `QWebChannel` (`ApplicationContext::setupDataBridge()` registers it as object
  `"dataBridge"`). Slots `getChartData()`, `getControlRanges()`, `saveChartImage(...)`.

### `src/services/storage/` (target `storage`)
- **`UnifiedInfoStorage`** (`QML_ELEMENT`) — the central in-memory data store: device
  identity (`sn`, `modelDevice`, `fwVersion`), device state, log data
  (`Q_PROPERTY QVector<Data::LogPoint> logData`), statistics (min/max/avg/median temp),
  violation/norm time strings, control ranges, company/location/responsible metadata,
  preset index. Large `Q_PROPERTY` surface consumed directly by QML and by
  `StorageExportAdapter` for report generation. Delegates log parsing to `LogProcessor`.
- **`LogProcessor`** — parses raw device log bytes into `ProcessedLogBatch`/`LogPoint`s.

## `src/utils/`
- **`Logger`** (`logging.h/.cpp`) — static wrapper around spdlog (`spdlog::rotating_file_sink`).
  `Logger::logInfo/logError/logWarning(QString)`. Used throughout services/core.
- **`data_structures.h`** — shared POD/enum types: `Sensors::ReadingType`, `Device::DeviceState`,
  `TableIntervals::RangeTableEntry`, `TableViolations::ViolationCounters`,
  `Data::LogPoint`/`Inspection`, `ProcessedLogBatch`.

## `src/ui/`
- **`qml/Main.qml`** — top-level `Window`, tab bar (`CustomTabButton`) switching between
  pages loaded via `loadPage(index)`: Main/Charts/Reports/Help/Device/Daemon pages.
- **`qml/MainPage.qml`** — primary device dashboard; imports `fs_service.Services`
  (`SerialDispatcher`), `fs_service.Storage` (`DeviceInfo`), `fs_service.Sensors`,
  `fs_service.DeviceStates`; listens to `SerialDispatcher.onLogsReadFinished`/
  `onFailedToConnect`.
- **`qml/DaemonPage.qml`** — settings UI for the daemon-triggered report feature (see
  `existing-settings.md`).
- **`qml/ReportsPage.qml`** — currently an **empty stub** (`Item {}`), no report-config UI.
- **`qml/ChartsPage.qml`** — hosts a `WebEngineView` pointed at `charts/page.html`
  (Chart.js), fed via `QWebChannel`/`DataBridge`.
- Other QML files are shared widgets: `CustomComboBox`, `CustomRangeSlider`,
  `LabeledCheckbox`, `LcdSign1/2`, `SevenSegmentDisplay`, `TableIntervals`,
  `TableViolations`, `DateInput`/`DateTimeInput`, etc.
- **`charts/`** — static HTML/JS assets (chart.js, qwebchannel.js, html2canvas, jspdf)
  bundled as Qt resources, rendered inside `ChartsPage.qml`'s WebEngineView.
- **`shaders/recolor-filter.frag.qsb`** — precompiled Qt Quick shader effect (.qsb),
  bundled as a resource.

## Notable dead / orphaned code found during this investigation
- `DaemonCore` — commented out of build, superseded by daemon-as-subprocess + CLI args.
- `ExportDispatcher` — source exists but not in CMakeLists, superseded by `ExportManager`.
- `SDReader` — referenced only in comments in `ApplicationContext`, `.cpp` files excluded
  from `storage`'s CMakeLists.
- `FS_Service.ini` — legacy config file copied next to the binary at build time but not
  read by any current C++ code (current settings use `config.ini` via `QSettings`, see
  `existing-settings.md`).
- `src/services/reports/combined_code.txt` — an 80KB stray text dump of exporter source,
  not part of the build; likely a leftover from an AI-assisted refactor/context dump.
