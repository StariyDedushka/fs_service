# Existing settings & "generate report on daemon trigger" feature

This documents the **current, real** implementation of the setting group that controls
what happens when the app is auto-launched by the background daemon: which report(s) get
generated, and whether the GUI window is shown ("opened"). Read this instead of
re-reading the source when working on the Setup Wizard.

## TL;DR

Three booleans in `Settings` (`fs_service.Storage` QML singleton `Settings`), persisted to
`config.ini` next to the executable via `QSettings`, edited on **`DaemonPage.qml`**
(reachable as a tab in `Main.qml`). They only take effect when the app is launched with
`device`/`port` positional CLI args (i.e. by the daemon) — see `ApplicationContext::
initSerialManager()` in `architecture.md`.

| Property | INI key | Meaning |
|---|---|---|
| `daemonGenReport` | `daemon/genReport` | Auto-generate PDF report once logs are read |
| `daemonGenTable`  | `daemon/genTable`  | Auto-generate XLSX table once logs are read |
| `daemonLaunchGui` | `daemon/launchGui` | Show the GUI window during a daemon-triggered launch (inverted: **true → GUI shown**, controls `ApplicationContext::m_nogui`) |

There is **no** "open program after report generation" setting distinct from
`daemonLaunchGui` — `daemonLaunchGui` is the closest existing analog (it gates whether
the whole QML UI loads at all during a daemon launch), and there is a *separate*,
always-on "open the generated file" behavior baked into each PDF exporter
(`QDesktopServices::openUrl`, not configurable, not related to daemon settings).
There is also no per-report-type selection UI beyond the two checkboxes
(report vs. table) — `ReportsPage.qml` (which one might expect to hold this) is an
**empty stub**.

## `ISettings` (`src/core/application/isettings.h`, `.cpp` is empty — pure interface)

Abstract base, `QObject`:
```
Q_INVOKABLE virtual QVariant value(const QString &key, const QVariant &defaultValue={}) const = 0;
Q_INVOKABLE virtual void setValue(const QString &key, const QVariant &value) = 0;
virtual bool contains(const QString &key) const = 0;
virtual void sync() = 0;
signals:
  void settingChanged(const QString &key, const QVariant &value);
```
- хранение: none itself — defines the key/value contract.
- API: generic `value`/`setValue`/`contains`/`sync`, plus a generic `settingChanged` signal
  fired by any concrete setter.
- persistence: delegated to subclass.
- consumers: `Settings` (only implementation).

## `Settings` (`src/core/application/settings.h/.cpp`)

`class Settings : public ISettings`, `Q_OBJECT`. Registered to QML as singleton instance
`fs_service.Storage` → `Settings` (`ApplicationContext::initializeQmlTypes()`,
`qmlRegisterSingletonInstance`). Also created directly in C++ and held by
`ApplicationContext::m_settings`.

- **хранение**: `QSettings m_settings` constructed with
  `QCoreApplication::applicationDirPath() + "/config.ini"`, `QSettings::IniFormat` —
  i.e. an ini file named `config.ini` sitting next to the built executable (NOT
  `FS_Service.ini`, which is a separate legacy/unused file copied by CMake — see
  `architecture.md`). Sections used: `[daemon]`, `[company]`.
- **API** (all `Q_PROPERTY` with `READ`/`WRITE`/`NOTIFY`, so bindable directly from QML):
  ```
  bool daemonGenReport() / setDaemonGenReport(bool)          → key "daemon/genReport"
  bool daemonGenTable()  / setDaemonGenTable(bool)           → key "daemon/genTable"
  bool daemonLaunchGui() / setDaemonLaunchGui(bool)          → key "daemon/launchGui"
  QString companyName()  / setCompanyName(QString)           → key "company/name"
  QString responsiblePerson() / setResponsiblePerson(QString)→ key "company/responsible"
  QString location()     / setLocation(QString)              → key "company/location"
  ```
  Plus inherited generic `value/setValue/contains/sync` from `ISettings`.
- **отчёты**: `daemonGenReport` and `daemonGenTable` are the only report-related toggles.
  There is no per-protocol (102/212/si3k) override and no enum/list of report *types* to
  choose from beyond "PDF report" vs "XLSX table" — both are simple booleans, both can be
  on simultaneously.
- **persistence**: every setter does a read-compare-write-`sync()`-emit pattern:
  ```cpp
  void Settings::setDaemonGenReport(bool enabled) {
      if (daemonGenReport() != enabled) {
          setValue("daemon/genReport", enabled);   // → m_settings.setValue + m_settings.sync() + emit settingChanged
          emit daemonGenReportChanged(enabled);
      }
  }
  ```
  `Settings::setValue()` always calls `m_settings.sync()` immediately (no batching), so
  every checkbox toggle in the UI is written to disk synchronously.
- **consumers**:
  - `ApplicationContext::parseOptions()` reads `daemonLaunchGui()` to compute `m_nogui`.
  - `ApplicationContext::initSerialManager()` reads `daemonGenReport()`/`daemonGenTable()`
    to decide whether to wire `SerialManager::logsReadFinished` to
    `ExportManager::generatePdf`/`generateTable` (only when `m_nogui` is true).
  - `ApplicationContext::initSettings()` has an alternate (dead/commented-out) wiring
    attempt connecting `Settings::daemonGenReportChanged`/`daemonGenTableChanged`
    directly to `ExportManager` — **not active**, real wiring is the one above.
  - `DaemonPage.qml` binds all three daemon booleans two-way via `Settings.<prop>`.
  - `companyName`/`responsiblePerson`/`location` — declared, but no confirmed QML consumer
    was found bound to these specific properties (searched `DaemonPage.qml`,
    `ReportsPage.qml`); `UnifiedInfoStorage` has its own independent
    `company`/`responsible`/`location` properties used by the exporters instead (see
    `StorageExportAdapter::getCompany/getLocation/getResponsible`) — these two sets are
    **not the same properties** and are not synced with each other as far as this
    investigation found.

## `ini.h` (`src/core/application/ini.h`)

Third-party single-header library **mINI v0.9.16** (MIT license, Danijel Durakovic) —
generic INI reader/writer with "lazy write" (preserves formatting/comments on partial
updates). Listed in `core`'s CMakeLists (`application/ini.h`) but **`Settings` does not
use it** — `Settings` uses `QSettings` directly. No `.cpp` includes `ini.h` (grep
confirmed zero includes anywhere in `src/`). Effectively unused/vestigial; likely staged
for a future settings backend or leftover from an earlier implementation.

## `DaemonPage.qml` (`src/ui/qml/DaemonPage.qml`) — the actual settings UI

Full contents are 3 `LabeledCheckbox` + hint `Text` pairs inside a styled panel:

1. **"Отчет при запуске"** ("Report on launch") →
   `checked: Settings.daemonGenReport`, `onCheckedChanged: Settings.daemonGenReport = checked`.
   Hint: *"Сгенерировать отчет при автозапуске фоновой утилитой"* ("Generate a report
   when auto-launched by the background utility").
2. **"Таблица при запуске"** ("Table on launch") → same pattern with
   `Settings.daemonGenTable`. Hint: *"Сгенерировать таблицу при автозапуске..."*.
3. **"Запуск с интерфейсом"** ("Launch with interface") → same pattern with
   `Settings.daemonLaunchGui`. Hint: *"Открыть приложение с включенным интерфейсом при
   автозапуске фоновой утилитой"* ("Open the application with the interface enabled when
   auto-launched by the background utility") — **this is the closest existing analog to
   "open the program after report generation"**, though semantically it's "show GUI
   during daemon launch", checked *before* generation, not after.

No `import` beyond `QtQuick` and `fs_service.Storage` (for the `Settings` singleton). No
`ComboBox`/list for choosing *which* report type/format — just the two booleans above.

## `ReportsPage.qml` — empty stub

```qml
import QtQuick
import QtQuick.Controls

Item {
    id: root
}
```
Contains nothing. If a future Setup Wizard or settings redesign is meant to surface
"which reports to generate" more richly (e.g. per-device-type, or exposing
`ExportManager`'s available table/pdf formats), this page is the natural (currently
empty) place — it is wired into `Main.qml`'s tab bar but has no content today.

## Report generation orchestration (`ExportManager`, `src/services/reports/`)

- `ExportManager::registerTable(id, AbstractExportTable*)` /
  `registerPdf(id, AbstractPdfExporter*)` — populated once in
  `ApplicationContext::initExportManager()` with ids `"102"`, `"212"`, `"si3k"`.
- `setActiveTable(id)`/`setActivePdf(id)` — switched automatically whenever
  `SerialProtocolDispatcher::deviceFound(type)` fires (see `ApplicationContext::
  initConnections()`), so the exporters always track the currently connected device type.
- `Q_INVOKABLE void generateTable()` → `m_activeTable->generateTable()`.
- `Q_INVOKABLE void generatePdf()` → `m_activePdf->createPdf()`.
- Signals `tableGenerated()`, `pdfGenerated()`, `generationError(QString)` bubble up from
  the concrete exporter's `generated()`/`generationError()`.
- Report *types* that exist: PDF (`PdfExporter102/212/Si3k`) and XLSX table
  (`ExportTable102/212/Si3k`), one pair per device protocol — not user-selectable beyond
  which protocol is active.

### Daemon-triggered path (the actual "trigger" wiring)

In `ApplicationContext::initSerialManager()` (only entered when `m_nogui == true`, i.e.
launched by daemon with `daemonLaunchGui == false`):
```cpp
if (m_settings->daemonGenReport())
    connect(m_serialManager, &SerialManager::logsReadFinished,
            m_exportManager, &ExportManager::generatePdf);
if (m_settings->daemonGenTable())
    connect(m_serialManager, &SerialManager::logsReadFinished,
            m_exportManager, &ExportManager::generateTable);
QMetaObject::invokeMethod(m_serialManager, &SerialManager::updateAllData, Qt::QueuedConnection);
```
So: daemon launches app with `device port` args → `daemonFoundDevice` sets the active
protocol → `updateAllData()` is invoked on the serial manager → once all logs are read
(`logsReadFinished`), whichever of PDF/table generation was enabled in `Settings` runs
against the now-active exporter. No explicit `qApp->quit()` after generation was found —
the app keeps running its event loop headless (no window ever created since
`registerContextToQml`'s QML-loading branch is skipped when `m_nogui`).

### "Open after generation" behavior that does exist (unconditional, not a setting)

`AbstractPdfExporter::openPDF(const QString &filePath)` (in `abstractpdfexporter.h`):
```cpp
void openPDF(const QString &filePath) const {
    QFileInfo fileInfo(filePath);
    if (!fileInfo.exists()) { qWarning(...); return; }
    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
}
```
Called unconditionally at the end of `PdfExporter102/212/Si3k::createPdf()` (e.g.
`pdfexporter102.cpp:55`) — opens the generated **PDF file** in the OS's default PDF
viewer. This happens even in `m_nogui`/daemon mode, and is **not gated by any Settings
property** — it always fires after a PDF is created. It is unrelated to
`daemonLaunchGui` (which is about the *fs_service GUI window*, not the PDF viewer).
`ExportTable*::generateTable()` (XLSX) has no equivalent auto-open call (checked
`storageexportadapter`/`exporttable102.cpp` — no `QDesktopServices` usage there).

No single-instance/IPC mechanism (`QLocalServer`/`QLocalSocket`) or `QProcess`-based
"bring existing window to front" logic was found anywhere in `src/` — each daemon launch
is a fresh OS process; there's no mechanism to activate/raise an already-running GUI
instance.

## Summary table for the Setup Wizard work

| Concept the task description used | Actual implementation |
|---|---|
| "which reports get generated when daemon triggers" | `Settings.daemonGenReport` (PDF) + `Settings.daemonGenTable` (XLSX), both simple bools, UI in `DaemonPage.qml` |
| "whether to open the program after report generation" | No exact match. Closest: `Settings.daemonLaunchGui` — decides if the fs_service **window** appears at all during a daemon launch (checked pre-generation, controls `ApplicationContext::m_nogui`). Separately, PDFs are unconditionally opened in the system PDF viewer via `QDesktopServices::openUrl` after creation — always on, not configurable. |
| Storage | `QSettings` → `config.ini` (app dir), sections `[daemon]`/`[company]` |
| Config UI | `src/ui/qml/DaemonPage.qml` (3 checkboxes); `ReportsPage.qml` is an empty stub |
