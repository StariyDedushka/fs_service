# App version — single source of truth

**Source of truth**: the plain-text `VERSION` file at the repo root — one line, no
CMake syntax, no quotes. Edit that file and rebuild; nothing else defines a version
literal. `CMakeLists.txt` reads it into `PROJECT_VERSION` before `project()` runs;
`deploy/linux/build_rpm.sh` and `deploy/windows/build_installer.ps1` both read the
same file directly, independently of CMake.

(Before this, the version lived directly in `CMakeLists.txt`'s `project(fs_service
VERSION ...)` call, and both deploy scripts regex'd the number back out of that line.
Moved out to a plain file after that indirection caused a real bug: a build running
against a stale/pre-bump artifact showed the wrong version with no obvious single
place to check — a plain `VERSION` file is harder to lose track of and needs no
CMake knowledge to edit.)

## Propagation path

```
VERSION file (repo root, one line: "X.Y.Z")
        │
        ▼
CMakeLists.txt: file(STRINGS VERSION FS_SERVICE_VERSION LIMIT_COUNT 1)
                project(... VERSION ${FS_SERVICE_VERSION} ...)
        │
        ├─► configure_file(version.h.in → generated/version.h)   [APP_VERSION macro]
        │        │
        │        └─► main.cpp: QApplication::setApplicationVersion(APP_VERSION)
        │                 │
        │                 └─► ApplicationContext::appVersion()   [Q_PROPERTY, reads
        │                          │                               QCoreApplication::
        │                          │                               applicationVersion()]
        │                          ├─► Main.qml footer: "Версия {appContext.appVersion}"
        │                          └─► Main.qml window title suffix
        │
        ├─► set_target_properties(OUTPUT_NAME "fs_service-${PROJECT_VERSION}")
        │        → built exe is literally named fs_service-X.Y[.exe]
        │
        └─► (Windows only) configure_file(version.rc.in → generated/version.rc)
                 → FileVersion/ProductVersion/ProductName exe metadata
```

`ApplicationContext.appVersion` reads `QCoreApplication::applicationVersion()` rather
than including `version.h` a second time — one call site (`main.cpp`) sets it, every
consumer reads the same live value, no parallel definition to drift.

## Executable filename

`OUTPUT_NAME "fs_service-${PROJECT_VERSION}"` makes the *built* binary versioned on
every platform. What happens after that differs by platform, deliberately:

- **Linux**: `deploy/linux/fs-service.spec` renames the versioned build output to a
  fixed `fs_service` on install (`install -Dm755 .../fs_service-%{version}
  .../opt/fs_service/bin/fs_service`) — matches Linux convention (the version lives in
  the package `Version:` tag / RPM filename, not the installed binary name) and what
  the wrapper scripts already hardcode (`exec "$HERE/bin/fs_service"`).
- **Windows**: the versioned name survives all the way to the *installed* exe, per the
  explicit requirement that the exe filename itself show the version (e.g.
  `fs_service-1.0.exe`). This required three fixes in
  `deploy/windows/build_installer.ps1` (found during plan review — a single fixed
  literal wasn't enough):
  1. `Get-ChildItem -Filter "fs_service*.exe"` (wildcard, excluding anything with
     `daemon` in the name) instead of a hardcoded unversioned literal.
  2. The resolved `$ExeItem.Name` used for the `windeployqt` staged-path argument,
     not a literal `"fs_service.exe"`.
  3. That same resolved name passed to `ISCC` as `/DMyAppExeName=...`, and
     `fs_service.iss`'s `#define MyAppExeName` changed to only provide a fallback
     default (mirroring how `MyAppVersion` already works) rather than always
     hardcoding `"fs_service.exe"`.

The daemon executable (`appfs_service_daemon`/`.exe`) is intentionally **not**
versioned — it's an internal/background component, not user-facing, and versioning it
would need its own OUTPUT_NAME plus updates to both wrapper scripts for no real benefit.

## The daemon shares this version

`daemon/` (`appfs_service_daemon`) is built as a subdirectory of the same CMake
project and takes its version from the same repo-root `VERSION` file: its
`project(fs_service_daemon VERSION ${FS_SERVICE_VERSION})` reads the variable the
root `CMakeLists.txt` parsed out of `VERSION`, and `daemon/src/core/version.h.in`
turns that into its own `APP_VERSION` for the startup log header. One version per
release, so a daemon log line can never report a version that doesn't match the GUI
it was shipped with (it used to be a separate 0.1 alongside a 1.2.0 GUI, which is
exactly what confused users reading the then-shared log file).

The daemon's *executable filename* is still unversioned on purpose — it is an
internal/background component, not user-facing, and versioning it would need its own
`OUTPUT_NAME` plus updates to both wrapper scripts for no real benefit.

## Windows executable metadata

`src/core/version.rc.in` → `configure_file()` → `generated/version.rc`, added to the
`fs_service` target's sources only under `if(WIN32)`. Populates ProductVersion,
FileVersion, ProductName, FileDescription, CompanyName — visible in Explorer's file
Properties dialog and various installer/deployment tooling that reads exe metadata.
Not built or referenced on Linux.

## Installer/package version

`fs_service.iss` and `fs-service.spec` read the version via `/DMyAppVersion=` /
`--define "app_version ..."`, both passed in by their respective wrapper scripts
(`build_installer.ps1` / `build_rpm.sh`), which read the `VERSION` file directly —
not by parsing `CMakeLists.txt`. Running `ISCC`/`rpmbuild` directly against the
`.iss`/`.spec` file without going through the wrapper script falls back to each
file's own hardcoded `"1.0"` default instead (documented in both files) — expected,
not a bug: those are for a manual/direct invocation, not the normal build path.
