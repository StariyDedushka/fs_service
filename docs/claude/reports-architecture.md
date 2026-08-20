# `src/services/reports/` — Architecture Reference

Read-only research doc. Purpose: extract the *pattern* (interfaces, DI, runtime
switching, ownership) from the reports library so it can be reused when
redesigning the serial/protocol layer. Not a description of report-generation
business logic.

**Frozen snapshot, now historical**: written against the pre-rename architecture
(`StorageExportAdapter`/`UnifiedInfoStorage`, since renamed/removed). For the current
state of this library, see `docs/claude/reports.md`.

## 1. Core interfaces

### `IExportDataProvider` (`iexportdataprovider.h`)
`QObject` subclass, pure-virtual contract, **not** `QML_ELEMENT`/`QML_INTERFACE`
(it's a C++-only seam — QML never touches it directly).

- ~26 pure-virtual getters: log data (`getLogData() -> QVector<Data::LogPoint>`),
  device metadata (`getSn`, `getModelDevice`, `getCompany`, `getLocation`,
  `getResponsible`), time strings, control ranges by `Sensors::ReadingType`,
  statistics (max/min/avg/median temp & humidity), violation strings,
  protocol-specific ints (`getTimezone`, `getMeasureInterval`, `getStartDelay`),
  inspections.
- One signal: `dataChanged()`.

**Assessment: not clean/minimal.** It's a wide, flat bag of ~26 getters shaped
directly by what `UnifiedInfoStorage` happens to expose — it doesn't model an
abstract "exportable dataset," it mirrors one concrete storage class's API
surface (e.g. `getStartDelay()`, `getTimezone()` are protocol-parsing leftovers,
not generic export concepts). It *is* a real seam (consumers only see this
interface, never `UnifiedInfoStorage`), but it's an interface designed
top-down from one implementation, not from what a table/PDF renderer actually
needs. `dataChanged()` is declared but **never emitted** by the only
implementation (`StorageExportAdapter`) — dead signal, no live-update wiring.
`iexportdataprovider.cpp` exists but only defines an out-of-line default
constructor `IExportDataProvider::IExportDataProvider() {}` that doesn't even
match the header's signature (`explicit IExportDataProvider(QObject* parent)`)
— it's stray, non-functional, effectively dead code not exercised at link time
(the header already fully defines the ctor inline).

### `AbstractExportTable` (`abstractexporttable.h`)
```cpp
class AbstractExportTable : public QObject {
    Q_OBJECT
    QML_INTERFACE
    QML_UNCREATABLE("Interface for table exporters")
public:
    explicit AbstractExportTable(IExportDataProvider *dataProvider, QObject *parent = nullptr);
public slots:
    virtual void generateTable() = 0;
    virtual void setTableSettings(uint timeStep, bool headersOnEachPage) { }
signals:
    void generated();
    void generationError();
protected:
    IExportDataProvider *m_dataProvider = nullptr;
};
```
`QML_INTERFACE` + `QML_UNCREATABLE`: QML can hold/observe instances (typed as
this interface) but never construct one — construction is exclusively a C++/DI
concern. `setTableSettings` has a default no-op body (soft-optional override).
`m_dataProvider` is stored as a raw pointer, non-owning (parent-owned
elsewhere). `abstractexporttable.cpp` exists on disk but is **empty**.

### `AbstractPdfExporter` (`abstractpdfexporter.h`)
Same shape as above but plain `QML_UNCREATABLE` (no `QML_INTERFACE` — likely an
oversight/inconsistency, not a deliberate distinction). Adds
`createPdf()`, `createHeader()`, and three settings no-op setters
(`setInspectionsIncluded`, `setTableIncluded`, `setHeaderIncluded`). Also
carries a **non-virtual concrete helper**, `openPDF(QString)`, implemented
inline in the header — shared behavior lives on the abstract base as a
protected method, not duplicated per subclass. This is the one place code
reuse beyond pure interface actually happens.

## 2. Concrete implementations

Three parallel families, one per device protocol: `102`, `212`, `Si3k`.

**Tables** (`ExportTable102/212/Si3k`): headers are structurally near-identical
— same private method set (`initTable`, `generateHeader`, `createFile`), same
field set (6 `QXlsx::Format` members, `QXlsx::Document m_xlsx`, `m_timeStep`,
`m_row`, `m_headersOnEachPage`, `m_defaultPath`). `Si3k` adds one extra
constant (`m_maxPerPage`) for pagination. No shared base class beyond
`AbstractExportTable` — every formatting setup (`initTable`), header layout,
and file-writing loop is **copy-pasted and reimplemented per protocol** with
only cell content and layout numbers differing. Confirmed: **substantial
boilerplate duplication**, not factored into a shared table-writer base.

**PDFs** (`PdfExporter102/212/Si3k`): `102`/`212` are minimal stubs sharing an
identical shape (`createPdf`, `createHeader`, two inline no-op setters,
`m_filePath`). `Si3k` is materially larger/richer — owns a `QPdfWriter`
directly, implements all three settings setters non-trivially, and adds four
private `draw*Page`/`drawTableHeader` helpers. So the three PDF exporters are
*not* symmetric in effort; `Si3k` is a real implementation, `102`/`212` look
like unfinished/placeholder siblings. No shared base beyond
`AbstractPdfExporter` (which does supply the one shared `openPDF()` helper).

**Net finding:** three per-protocol pairs (table + PDF) = 6 concrete classes,
each hand-rolling near-duplicate scaffolding. A cleaner version of this
pattern would factor the common Excel/PDF scaffolding into a shared base
(template-method style) and let subclasses override only the genuinely
protocol-specific parts (column layout, header text, row content). This
library doesn't do that — worth avoiding when copying the pattern.

## 3. `StorageExportAdapter` — the adapter

```cpp
class StorageExportAdapter : public IExportDataProvider {
    explicit StorageExportAdapter(UnifiedInfoStorage *storage, QObject *parent = nullptr);
    // every IExportDataProvider getter overridden, one line each:
    QString getSn() const override { return m_storage->getSn(); }
    ...
private:
    UnifiedInfoStorage *m_storage;
};
```
**Clean, textbook adapter** — every method is a pure one-line delegation to
`m_storage`, no business logic, no leaked storage types in the public surface
(everything crosses the boundary as plain `QString`/`double`/`QVector<...>`
value types already defined in `data_structures.h`, not storage-internal
types). Worth copying as a pattern: *interface owned by the consuming layer,
adapter owned by/pointing at the producing layer, zero logic in the adapter.*

**Data flow is pull, not push.** The adapter holds a raw `UnifiedInfoStorage*`
and every getter re-reads storage live on each call — there is no caching, no
subscription to storage's change signals, and (as noted above) `dataChanged()`
is never emitted. Callers (`ExportTableNNN::generateTable()`) call
`m_dataProvider->getSn()` etc. synchronously at generation time and assume the
storage snapshot is current. This is exactly the dependency the serial-layer
redesign wants to avoid — the interface shape (`IExportDataProvider`) is fine
to imitate, but its concrete pull-from-a-god-object realization
(`StorageExportAdapter` -> `UnifiedInfoStorage`) is the anti-pattern, not a
model to reuse. If the new serial layer needs a similar seam, prefer push
(adapter subscribes to producer signals and caches, or the interface itself
carries only what's needed rather than mirroring one class's full API).

Contrast: elsewhere in the app, `DataBridge` (`databridge.h/.cpp`) is a
**push**-based sibling used for QML chart data — it has `onLogDataReady`,
`onControlRangeReady`, `onInspectionsReady` slots fed by signals from
`SerialProtocolDispatcher`/`UnifiedInfoStorage`, caches the last payload, and
re-emits `dataUpdated`/`controlRangesUpdated`. It shows the app already has a
working push-based pattern available; the reports library simply didn't use
it for `IExportDataProvider`.

## 4. `ExportManager` — registry + facade

```cpp
class ExportManager : public QObject {
    Q_PROPERTY(QStringList availableTables ...)
    Q_PROPERTY(QStringList availablePdfs ...)
    Q_PROPERTY(QString activeTableType ...)
    Q_PROPERTY(QString activePdfType ...)
    explicit ExportManager(IExportDataProvider *dataProvider, QObject *parent = nullptr);
    void registerTable(const QString &id, AbstractExportTable *table);
    void registerPdf(const QString &id, AbstractPdfExporter *pdf);
    Q_INVOKABLE void setActiveTable(const QString &id);
    Q_INVOKABLE void setActivePdf(const QString &id);
    Q_INVOKABLE AbstractExportTable* activeTable() const;
    Q_INVOKABLE AbstractPdfExporter* activePdf() const;
    Q_INVOKABLE void generateTable();  // delegates to activeTable()->generateTable()
    Q_INVOKABLE void generatePdf();    // delegates to activePdf()->createPdf()
};
```
Two `QMap<QString, T*>` registries (tables, pdfs), string-keyed by protocol id
(`"102"`, `"212"`, `"si3k"`). `setActiveTable`/`setActivePdf` just look up the
map and swap a pointer + emit a changed signal — no construction, no teardown,
all instances are pre-registered and live for the app's lifetime.
`generateTable`/`generatePdf` are pure delegation to whichever concrete
instance is currently active, with a null-check fallback that emits
`generationError`. **`ExportManager` is thin** — registry + facade + a bit of
signal wiring at registration time (`connect(table, &generated, this,
&tableGenerated)` for every registered table/pdf, so *its own* signals fan in
from all registered instances, not just the active one). No business logic,
no protocol-specific branching.

**Trigger for switching:** `ApplicationContext::initConnections()` connects
`SerialProtocolDispatcher::deviceFound` to a lambda that (a) syncs the active
serial protocol and (b) calls `m_exportManager->setActiveTable(type)` /
`setActivePdf(type)` using the same string id (`"102"`/`"212"`/`"si3k"`) the
protocol layer uses. So the *protocol id string* is the single source of truth
threading through both the serial dispatcher and the export manager — one
signal, two `setActiveX(id)` calls, no separate mapping table.

## 5. `ExporterSignalProxy` — stable rebindable facade for QML

```cpp
class ExporterSignalProxy : public QObject {
    Q_OBJECT
    QML_ELEMENT
public:
    void connectTo(QObject *exporter) {
        if (m_current) disconnect(m_current, nullptr, this, nullptr);
        m_current = exporter;
        if (!exporter) return;
        connect(exporter, SIGNAL(generated()), this, SIGNAL(generated()));
        connect(exporter, SIGNAL(generationError()), this, SIGNAL(generationError()));
    }
signals:
    void generated();
    void generationError();
private:
    QObject *m_current = nullptr;
};
```
**Problem it solves:** QML needs a stable, always-valid singleton to bind
`Connections { target: ExporterProxy }` against (see
`src/ui/qml/ChartsPage.qml:315`). But the *actual* emitter of `generated()`/
`generationError()` changes identity every time `setActiveTable`/
`setActivePdf` swaps which concrete exporter is active — QML can't re-bind its
`target` every time that happens without fragile plumbing. The proxy is a
**fixed-identity relay**: QML registers interest in the proxy once, forever;
C++ repoints the proxy's upstream connection whenever the active exporter
changes.

**Rewiring mechanism** (in `ApplicationContext::initExportManager()`):
```cpp
m_exporterProxy = new ExporterSignalProxy(this);
connect(m_exportManager, &ExportManager::activeTableChanged, this, [this]() {
    m_exporterProxy->connectTo(m_exportManager->activeTable());
});
connect(m_exportManager, &ExportManager::activePdfChanged, this, [this]() {
    m_exporterProxy->connectTo(m_exportManager->activePdf());
});
```
Every time the manager's active-table/active-pdf pointer changes, a lambda
fires `connectTo()` again: disconnect from whoever was wired before, connect
fresh to the new active instance's `generated`/`generationError` signals, and
those pass through unchanged to the proxy's own signals of the same name.
`connectTo` uses `QObject*` + `SIGNAL()`/`SLOT()` macro string-based `connect`
rather than the modern pointer-to-member overload — presumably because it
needs to accept either `AbstractExportTable*` or `AbstractPdfExporter*`
through one method without templating; both interfaces declare identically-
named/shaped signals so the string-based connect works across either type.
This is **directly reusable**: any "one of several interchangeable
polymorphic backends, but QML needs a fixed target" situation (a redesigned
`SerialProtocolDispatcher` that swaps `Protocol102`/`Protocol212`/
`ProtocolSi3k` instances) can use the identical proxy-with-`connectTo()`
mechanism to give QML a stable binding target across protocol switches.

## 6. Dependency injection / ownership

- **Construction site:** all of it happens in
  `ApplicationContext::initExportManager()` — ApplicationContext is the
  composition root for this subsystem, nothing self-assembles.
- **Ownership:** everything uses QObject parent/child, all rooted at
  `ApplicationContext` (`this`) directly or transitively:
  - `m_exportDataProvider = new StorageExportAdapter(m_unifiedStorage, this)`
    — parent is `ApplicationContext`.
  - `m_exportManager = new ExportManager(m_exportDataProvider, this)` — parent
    is `ApplicationContext`.
  - Each concrete table/pdf exporter is parented to **`m_exportManager`**, not
    to `ApplicationContext` directly: `new ExportTable102(m_exportDataProvider,
    m_exportManager)`. So `ExportManager` owns its registered exporters via Qt
    parent/child even though its own field is a raw, non-owning
    `AbstractExportTable*` — ownership is expressed through the constructor's
    `parent` argument, not through the registry map.
  - `m_exporterProxy = new ExporterSignalProxy(this)` — parent is
    `ApplicationContext`.
  - `IExportDataProvider *m_exportDataProvider`, `ExportManager
    *m_exportManager`, `ExporterSignalProxy *m_exporterProxy` are declared as
    plain (non-owning-looking, but parent-owning) raw pointer members on
    `ApplicationContext` — no smart pointers anywhere in this subsystem.
- **Injection style: constructor injection**, consistently. Every concrete
  exporter's constructor signature is `(IExportDataProvider *dataProvider,
  QObject *parent = nullptr)` and immediately forwards `dataProvider` into
  `AbstractExportTable`/`AbstractPdfExporter`'s constructor, which stores it
  in `m_dataProvider`. There is no setter-injection path for the data
  provider — it's mandatory and supplied at construction, matching the
  `Q_ASSERT(m_storage)` in `StorageExportAdapter`'s own constructor (fail
  fast on missing dependency). The **same single `IExportDataProvider*`
  instance is shared by all six concrete exporters** — one adapter, injected
  into every consumer, not one adapter per exporter.
- **QML registration:** `ExportManager` is exposed as a QML singleton
  (`qmlRegisterSingletonInstance("fs_service.Reports", ..., "ExportManager",
  m_exportManager)`), `ExporterSignalProxy` too (`"fs_service.Services" ...
  "ExporterProxy"`). Concrete exporters and the adapter are never registered
  with QML at all — QML only ever sees `ExportManager` (facade) and
  `ExporterSignalProxy` (stable signal relay); `AbstractExportTable`/
  `AbstractPdfExporter` pointers returned by `activeTable()`/`activePdf()`
  are `QML_UNCREATABLE`, so QML can observe/pass them around as typed
  interface pointers but never instantiate one itself.

## 7. Honest weaknesses

- **Duplication across the three per-protocol pairs.** No shared base beyond
  the thin abstract interfaces — Excel formatting setup, header-writing, and
  file-path logic is copy/pasted three times per table exporter with no
  template-method factoring. A redesign should extract the common scaffolding
  into a shared (possibly abstract) base and let subclasses fill in only the
  genuinely protocol-specific bits.
- **`IExportDataProvider` is not minimal.** ~26 methods, shaped by one
  concrete storage class rather than by actual consumer needs (verified: some
  getters like `getStartDelay`/`getTimezone` read as storage internals leaking
  through, not export-domain concepts).
- **Dead/never-emitted signal.** `dataChanged()` on the interface is declared
  but nothing ever emits it — either finish the push-update path or drop the
  signal; as shipped it's decorative.
- **Stray non-functional files.** `abstractexporttable.cpp` is empty;
  `iexportdataprovider.cpp` defines a constructor whose signature doesn't even
  match the header. Both are harmless because the header already fully
  defines everything inline, but they're dead weight/confusion risk.
- **`ExportDispatcher` / `PdfExporterDispatcher`** (`exportdispatcher.h/.cpp`,
  `pdfexporterdispatcher.h/.cpp`) are **dead code** — present on disk but
  **absent from `CMakeLists.txt`**, so never compiled. Comparing their shape
  to `ExportManager`: they are near-identical single-purpose registries (one
  per abstract type: `ExportDispatcher` for tables only, `PdfExporterDispatcher`
  for PDFs only) with extra unregister-and-auto-reselect-next logic that
  `ExportManager` deliberately dropped (`ExportManager::unregisterTable` just
  clears the active id rather than picking a replacement). They also contain
  commented-out dead hooks (`onActiveStorageChanged`/`activeStorageChanged`)
  suggesting an earlier design that tried to push storage-change
  notifications through the dispatcher directly. Plausible reason they were
  abandoned: `ExportManager` unifies table+pdf registries into one facade
  object (simpler for `ApplicationContext`/QML to hold one object instead of
  two), and the auto-reselect-on-unregister behavior was likely unneeded
  complexity since exporters are registered once at startup and never
  unregistered in practice. Lesson: an unused, more "clever" variant
  (auto-reselection) was replaced by a dumber, adequate one — evidence that in
  this codebase simpler registries won over featureful ones.
- **`AbstractPdfExporter` lacks `QML_INTERFACE`** while `AbstractExportTable`
  has it — asymmetry with no apparent reason, looks like an oversight rather
  than an intentional distinction.
- **`102`/`212` PDF exporters look unfinished** relative to `Si3k` (no real
  settings behavior, minimal body) — if copying this pattern, don't copy the
  implication that "same interface" excuses wildly uneven implementation
  effort per concrete class.

---

## Patterns worth copying for the serial/protocol redesign

- **Interface + `QML_UNCREATABLE` (+ `QML_INTERFACE` where QML must type-check
  against it) for the abstract contract**; concrete implementations stay
  C++-only and are never QML-constructible.
- **Constructor injection, mandatory dependency, fail-fast** (`Q_ASSERT` in
  the adapter) — no setter-injection ambiguity about whether a dependency is
  present yet.
- **Registry + facade object** (`ExportManager`-style): a thin QObject holding
  `QMap<QString, Interface*>`, `setActiveX(id)`/`activeX()`, and pure
  delegation methods. Keep it free of business logic. Prefer this over a
  separate dispatcher-per-interface (see `ExportDispatcher` postmortem above)
  if the redesign has multiple parallel interfaces (e.g. table + pdf, or read
  + write) — one facade beats two near-identical registries.
  - **Note:** `ExportManager` unregisters without auto-reselecting a
    replacement — a deliberate simplification versus the abandoned
    `ExportDispatcher`. If the new design's active object is *never*
    unregistered at runtime (only swapped), don't build reselect-on-remove
    logic; it's dead complexity here.
- **String-id keyed switching driven by one signal.** A single upstream
  signal (`deviceFound(QString type)`) drives `setActiveX(type)` calls using
  the exact same id vocabulary the producing layer already uses — no separate
  translation/mapping table needed if both sides agree on id strings.
- **Signal proxy with `connectTo(QObject*)` re-wiring** (`ExporterSignalProxy`)
  for exposing a *stable* QML-bindable object across an underlying
  polymorphic instance swap: disconnect-old / connect-new on every
  active-instance-changed signal, using signal-name-based `connect` so one
  proxy method works across multiple interface types with identically-shaped
  signals. This is the single most directly transplantable piece for a
  redesigned `SerialProtocolDispatcher`.
- **Adapter pattern for isolating consumers from a concrete data source**:
  pure delegation, no logic, plain value types crossing the boundary — good
  shape to imitate *if* paired with push/event-driven updates rather than
  live pull-through (see pitfall below).
- **QObject parent/child ownership rooted at a single composition object**
  (`ApplicationContext`), with owned collections of interface pointers held
  as raw, non-owning pointers in maps — ownership lives in the constructor's
  `parent` argument, lookup structures don't need to also own.

## Pitfalls to avoid

- **Don't shape the abstract interface after one concrete backend's full API.**
  `IExportDataProvider` mirrors `UnifiedInfoStorage` almost 1:1; design the
  interface from what consumers actually need, not from what one
  implementation happens to expose. The serial redesign explicitly wants to
  avoid `UnifiedInfoStorage` — copying an interface shaped by it would
  reintroduce the coupling one level removed.
  - Prefer **push/event-driven** adapters (subscribe + cache, like the
    existing `DataBridge`) over **pull-through** adapters (like
    `StorageExportAdapter`) that re-read a live external object on every
    call with no update signal wired — the latter is exactly the anti-pattern
    the serial redesign is trying to get away from.
- **Don't let concrete sibling implementations duplicate scaffolding.** The
  three table exporters and three PDF exporters largely copy-paste structure;
  factor shared mechanics into a common intermediate base (template method)
  before adding new protocol siblings.
- **Don't leave a declared-but-unemitted signal** (`dataChanged()`) or
  dead/mismatched constructor files (`abstractexporttable.cpp`,
  `iexportdataprovider.cpp`) lying around — either wire them up or delete
  them; both patterns exist here and are pure debt.
- **Don't build a second, near-duplicate registry per interface type** the
  way `ExportDispatcher`/`PdfExporterDispatcher` did before being abandoned in
  favor of the unified `ExportManager` — if the new design needs to manage
  more than one kind of interchangeable interface, prefer one facade over
  parallel single-purpose ones.
- **Don't apply `QML_INTERFACE` inconsistently** across sibling abstract
  classes without a documented reason (`AbstractExportTable` has it,
  `AbstractPdfExporter` doesn't) — decide once, apply uniformly.
