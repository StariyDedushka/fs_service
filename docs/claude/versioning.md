# App version — single source of truth

**Source of truth**: root `CMakeLists.txt`'s `project(fs_service VERSION 1.0 ...)`.
Nothing else defines a version literal — every place the version is visible reads it,
directly or indirectly, from `PROJECT_VERSION`.

## Propagation path

```
CMakeLists.txt: project(... VERSION X.Y ...)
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

## Windows executable metadata

`src/core/version.rc.in` → `configure_file()` → `generated/version.rc`, added to the
`fs_service` target's sources only under `if(WIN32)`. Populates ProductVersion,
FileVersion, ProductName, FileDescription, CompanyName — visible in Explorer's file
Properties dialog and various installer/deployment tooling that reads exe metadata.
Not built or referenced on Linux.

## Installer/package version

`fs_service.iss` and `fs-service.spec` already read the version via `/DMyAppVersion=`
/ `--define "app_version ..."`, both ultimately sourced from the same
`CMakeLists.txt` `project()` line (`build_installer.ps1` greps it directly;
`build_rpm.sh` does the same). No separate version to keep in sync there.
