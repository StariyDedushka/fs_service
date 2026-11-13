# Windows packaging (installer)

`build_installer.ps1` is the single command for a release: it configures and builds
fs_service in Release **in parallel** (`cl /MP` for compilation, `cmake --build
--parallel <cores>` / MSBuild `/m` for independent targets and their link steps), runs
the full `ctest` suite, runs `windeployqt` to stage every Qt/WebEngine runtime file it
needs next to the exe, then compiles `fs_service.iss` with Inno Setup into a single
`FSServiceSetup-<version>.exe` under `dist\`.

**Release rule:** no installer for an untested build. `ctest` runs between build and
packaging (and again with `-L realdata`) and a single failure aborts the script before
staging starts. The `realdata` tests parse committed captures from physical devices in
`tests/data/`; they fail rather than skip when a sample is missing. Adding a device
type or changing a parser/report without a real sample is not a releasable change.

**Exact-version packaging:** the script resolves `fs_service-<VERSION>.exe`
specifically and aborts if its `ProductVersion` differs from `VERSION`. Do not relax
this back to a `fs_service*.exe` wildcard: the 1.3.1 setup packaged a leftover
`fs_service-1.3.0.exe` from the same build tree, so installing 1.3.1 still launched
1.3.0. The installer also deletes old `fs_service-*.exe` files from the install
directory and re-points an existing autostart entry at the new exe.

**Parallelism note:** `/MP` parallelizes the translation units inside one target;
`/m` parallelizes targets, hence the links of fs_service, the daemon and the tests run
concurrently. A *single* MSVC `link.exe` invocation has no supported multithreading
switch — cross-target parallelism is what "parallel linking" means here.

## Prerequisites

- Qt 6.10 or newer for Windows (either MSVC or MinGW — see "MSVC note" below), with
  `windeployqt6.exe`/`windeployqt.exe` and `qmake6.exe`/`qmake.exe` present under
  its `bin\`. (The project used to require exactly 6.11 — that turned out to be
  unnecessary, see "Fixed: the Qt 6.11 requirement was wrong" below. 6.10.x works.)
- CMake, and a matching compiler toolchain on `PATH` (Visual Studio's Developer
  environment for MSVC, or MinGW-w64 for that toolchain). Ninja is used
  automatically if it's on `PATH`; otherwise CMake falls back to its default
  generator (typically the newest installed Visual Studio).
- [Inno Setup 6](https://jrsoftware.org/isinfo.php) — free, `ISCC.exe` needs to be
  on `PATH` or at its default install location
  (`C:\Program Files (x86)\Inno Setup 6\ISCC.exe`).

## Run it

```powershell
deploy\windows\build_installer.ps1
# or, if Qt isn't on PATH:
deploy\windows\build_installer.ps1 -QtDir C:\Qt\6.10.2\msvc2022_64
```

**Run this from an already-open PowerShell window**, not by double-clicking the
`.ps1` file in Explorer — see "Fixed: silent failure" below for why.

Output: `dist\FSServiceSetup-<version>.exe`.

## fs_service_daemon ships in the same installer

The daemon is part of this repo (`daemon/`) and the root `CMakeLists.txt` builds it
as a subdirectory, so the single build this script runs always produces
`appfs_service_daemon.exe` alongside `fs_service.exe` — no separate build step and
no sibling checkout. A missing daemon build is a hard error here, not a warning: a
setup package silently shipped without the daemon would install an app whose
autostart never works. This script stages and packages both into the same installer
automatically.

**Not done here, a deliberate scope call**: no Start Menu shortcut, autostart entry,
or scheduled task was added for the daemon — it's staged into `{app}` alongside
`fs_service.exe` (Inno Setup's `[Files]` already wildcards the whole staged
directory, so no `.iss` change was needed for that part), but nothing launches it
automatically after install. Add that explicitly (e.g. a `[Run]`/registry `Run` key
entry in `fs_service.iss`, or a scheduled task) if the daemon is meant to start
automatically — wasn't assumed here since how/when it should run wasn't specified.

## Fixed: three real bugs that were causing exactly this "fails silently" symptom

All root-caused and fixed after a report of this script failing with no visible
error, using an isolated Fedora-Qt-6.10.3 test build (and, for bugs 2/3, a fully
clean `CMakeCache.txt`/`_deps`-deleted reconfigure) to verify each empirically
rather than guessing:

1. **The Qt 6.11 requirement was wrong.** The root `CMakeLists.txt` required Qt
   6.11 exactly (`find_package(Qt6 6.11 REQUIRED ...)`), but nothing in the
   codebase actually needs a 6.11-only API — confirmed by building the *entire*
   project (every `.cpp` and every `.qml` file) against Qt 6.10.3 with zero errors.
   6.11 was just whatever happened to be installed on the original dev machine, not
   a real requirement. The project now requires 6.10, which unblocks building
   against any Qt 6.10.x install — including yours.
2. **A from-scratch build's final link step was broken**, independent of Qt
   version. `src/utils/CMakeLists.txt` linked a hand-declared `IMPORTED` library
   pointing at a hardcoded path, `include/spdlog/build/libspdlog.a` — a file that
   only exists if someone had *already, separately, manually* built spdlog at that
   exact location beforehand. It was never produced by this project's own build
   process (the root `CMakeLists.txt`'s `FetchContent_MakeAvailable(spdlog)` builds
   a *different* spdlog target at a different path entirely). On any machine where
   that file doesn't already happen to exist — which includes essentially any
   fresh checkout, yours included — the final link of `fs_service.exe` failed with
   "no rule to make target .../libspdlog.a", **after** the compiler had already
   silently succeeded on every single source file. Fixed by linking the actual
   `spdlog::spdlog` target `FetchContent` already builds, instead of a second,
   disconnected, broken reference to a file nothing creates.
3. **QXlsx had the identical problem, worse.** `src/services/reports/CMakeLists.txt`
   linked `${QXLSX_LIB_DIR}/libQXlsx.a` from a path hardcoded to this specific
   machine's home directory (`/home/.../fs_service/include/QXlsx-1.5.0/install/...`)
   — literally could not exist on any other machine, and was a Linux `.a` regardless.
   Fixing it to link the `QXlsx::QXlsx` `FetchContent` target (matching the spdlog
   fix) surfaced a *third*, independent bug: that `FetchContent_Declare(QXlsx ...)`
   never actually worked at all — the QXlsx GitHub repo has no `CMakeLists.txt` at
   its root, the real project is nested in a `QXlsx/` subdirectory, and without
   `SOURCE_SUBDIR QXlsx` the clone succeeded but nothing was ever built from it, no
   error, the target just silently never existed. This is almost certainly why the
   hardcoded-path workaround existed in the first place — the "correct" path was
   never functional to begin with. Both fixes were verified with a fully clean
   reconfigure (`CMakeCache.txt`/`CMakeFiles`/`_deps` all deleted first) to rule out
   any stale-cache masking, not just an incremental rebuild.
4. **The "silent" part**: `build_installer.ps1` itself wasn't silent — a
   double-clicked `.ps1` opens a console window that closes the instant the script
   exits, whether that's success or failure, so any error message flashed and
   vanished before it could be read. The script now wraps everything in
   try/catch, prints the real failure message explicitly on a red line, and pauses
   with "Press Enter to close this window" before exiting either way — plus this
   README now says to run it from an already-open terminal, which sidesteps the
   problem entirely.

Combined, (1)/(2)/(3) — most likely (2)/(3), since both fail regardless of Qt
version, and would have failed on *any* machine, not just yours — are almost
certainly what actually happened; (4) is why nothing was visible when it did.

## MSVC note (a real fix, already applied)

The root `CMakeLists.txt` used to unconditionally pass `-fuse-ld=mold` and `-pipe` to
the compiler/linker — both are GCC/Clang-only flags that MSVC's `cl.exe`/`link.exe`
don't understand, so a from-scratch MSVC build would have failed outright before it
ever got anywhere near packaging. This was fixed (not just documented) as part of
adding this deployment script, since the script can't produce a working installer
from a build that doesn't compile: both flags are now gated behind `if(NOT MSVC)` in
`CMakeLists.txt`, so a MinGW-w64 build on Windows still gets them (mold/-pipe both
work fine there) and only MSVC skips them. No other build-system changes were made.

## Why install to `%LocalAppData%` instead of Program Files

`fs_service.iss` sets `DefaultDirName={localappdata}\Programs\FS Service` and
`PrivilegesRequired=lowest` — a per-user install needing no admin rights, same
pattern VS Code/Discord/etc. use. Two reasons:

1. **No UAC prompt, no admin rights needed** — simpler for the kind of
   engineering-tool distribution this app is.
2. **Sidesteps a pre-existing app limitation**: `Settings` reads/writes
   `QCoreApplication::applicationDirPath() + "/config.ini"` (next to the exe) and
   `main.cpp` writes a `logs\` directory relative to the process's current working
   directory (`src/core/application/settings.cpp`, `src/core/main.cpp`). Installed
   under `C:\Program Files\`, a standard (non-elevated) user can't write there at
   all — settings wouldn't persist and log writes would fail. Installed under
   `%LocalAppData%`, both just work, because that directory is always writable by
   the user who installed it — no code change needed, this is a packaging-level
   choice, not a workaround patched into the app. The Start Menu/Desktop shortcuts
   also set `WorkingDir` to the install directory, so `logs\` lands somewhere
   predictable instead of wherever the shortcut happened to be launched from.
   
   **This was not otherwise fixed** — a proper fix (e.g. `Settings` using
   `QStandardPaths::AppConfigLocation`) is a real app-code change, out of scope for
   a packaging task. Worth doing eventually; flagged here so it isn't forgotten.

## What `windeployqt` stages, and the WebEngine fallback

`windeployqt --release --compiler-runtime --qmldir src\ui\qml` walks the built exe's
actual dependencies and QML imports, copying: Qt DLLs, plugins (platforms,
imageformats, tls, multimedia, sqldrivers, etc.), QML modules the app actually
imports, the MSVC runtime redistributables (`--compiler-runtime`), and — for a while
now, automatically — `QtWebEngineProcess.exe` plus its Chromium resource/translation
files, since it detects the `Qt6WebEngineCore`/`Qt6WebEngineQuick` dependency. The
script adds one safety net on top: after `windeployqt` runs, it checks whether
`QtWebEngineProcess.exe` actually landed in the staged output, and if not, copies it
plus `resources\`/`translations\qtwebengine_locales\` from the Qt install directly —
matching the same explicit-not-assumed approach the Linux `.rpm` script takes for the
same files, since neither can be verified against a real target machine here.

## Icon

`resources/icon.ico` (generated from the same `resources/icon.png` the runtime
window icon uses — see `docs/claude/app-icon.md`) is embedded directly into the
built `.exe` as a real Win32 resource, via `src/core/version.rc.in`'s
`IDI_ICON1 ICON "..."` line (added by the root `CMakeLists.txt`, `WIN32`-only).
That's what Explorer/taskbar/Alt-Tab/a raw file listing show for the exe itself,
and what shortcuts to it pick up automatically with no `[Icons]`
`IconFilename=` override needed. `fs_service.iss`'s `[Setup]` section also sets
`SetupIconFile=..\..\resources\icon.ico` for the installer wizard's own icon and
its Add/Remove Programs entry. Both are guarded to gracefully skip (not fail) if
`resources/icon.ico` doesn't exist yet.

## Not tested here

This script is **still not verified against a real Windows machine end-to-end** —
there is none available in this environment. What *has* been verified, empirically,
in an isolated Linux test build (not just read and assumed): the project compiles
and links cleanly against Qt 6.10.3 with the current `CMakeLists.txt`, and the
spdlog linking fix above actually resolves the "no rule to make target" failure
that a from-scratch checkout hit before. What's still unverified: the Windows-
specific steps themselves — `windeployqt`'s output for this exact app, Inno Setup
compiling `fs_service.iss`, and the installed app actually launching on Windows.
Please run it and report back anything that doesn't work.
