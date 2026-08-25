# Linux packaging (.rpm)

`build_rpm.sh` builds a self-contained `.rpm` — the executable plus its own bundled
copy of the Qt runtime, installed under `/opt/fs_service`, with a small wrapper on
`PATH` (`/usr/bin/fs_service`) that points Qt at that bundled tree before launching
the real binary.

## Run it

```sh
deploy/linux/build_rpm.sh
```

Requires `rpmbuild`, `ldd`, `desktop-file-validate` (Fedora:
`sudo dnf install rpm-build desktop-file-utils`), and a Qt 6.10+ install to bundle
from — auto-detected via `qmake6`/`qmake` on `PATH` (the system `qt6-qtbase` package
works fine — see below), or set `QT_PREFIX` explicitly:

```sh
QT_PREFIX=/home/you/Qt/6.11.0/gcc_64 deploy/linux/build_rpm.sh
```

Output lands in `~/rpmbuild/RPMS/x86_64/fs-service-<version>-1.<dist>.x86_64.rpm`.

## fs_service_daemon is bundled automatically, if present

If `fs_service_daemon` is checked out as a **sibling directory** of `fs_service`
(`../fs_service_daemon` relative to this repo — same layout the root
`CMakeLists.txt`'s `add_subdirectory(../fs_service_daemon ...)` expects), this script
packages it into the same `.rpm` automatically: `appfs_service_daemon` under
`/opt/fs_service/bin/`, plus a `/usr/bin/fs_service_daemon` wrapper (same pattern as
`fs_service`'s own `/usr/bin/fs_service` — points the dynamic loader at the bundled
Qt libs, then execs the real binary). Its Qt dependency set (Core/SerialPort/Gui) is
a strict subset of what's already bundled for fs_service, so no separate lib/plugin
directory is needed — `ldd` is still re-run against it independently rather than
assuming that, for the same "not hand-guessed" reason the rest of this script
already uses.

If the sibling checkout isn't present, this script just packages fs_service alone
(a note on stderr, not an error) — same graceful-skip behavior as the CMake and
Windows-installer side.

**Packaged from `git archive HEAD`, same as fs_service itself**: if
`fs_service_daemon` has uncommitted changes, this script warns and packages its last
*commit*, not the working tree — commit there first if you want local changes
included. (The Windows installer script doesn't have this caveat — it builds
directly from whatever's on disk, no git-archive step for either project.)

**Not done here, a deliberate scope call** (matching the Windows side): no autostart
mechanism (systemd unit, udev rule, etc.) was added — `fs_service_daemon` is
installed and runnable (`fs_service_daemon --execpath /usr/bin/fs_service`) but
nothing starts it automatically. Add that explicitly if it's meant to run
unattended — wasn't assumed since how/when it should run wasn't specified.

## Also fixed: the build itself was broken for any fresh checkout

Independent of packaging, `src/utils/CMakeLists.txt` and
`src/services/reports/CMakeLists.txt` used to link `spdlog`/`QXlsx` from hardcoded
paths to manually pre-built libraries (one relative, one an absolute path baked in
for one specific machine's home directory) instead of the project's own
`FetchContent`-based builds of both — meaning `rpmbuild`, or any from-scratch build
on any machine other than the original dev one, would have failed at the final link
step with "no rule to make target .../libspdlog.a" (or the QXlsx equivalent), *after*
every source file had already compiled successfully. Fixing the QXlsx reference also
surfaced a second, separate bug: `FetchContent_Declare(QXlsx ...)` was itself never
actually functional (missing `SOURCE_SUBDIR QXlsx` — the QXlsx repo's real CMake
project is nested, not at the repo root), so it silently built nothing. Full detail
in `docs/claude/task-state.md`. Both are now fixed and verified with a fully clean
reconfigure (`CMakeCache.txt`/`_deps` deleted, not just an incremental rebuild).

## Why bundle Qt instead of depending on system packages

The project originally required Qt 6.11 exactly
(`find_package(Qt6 6.11 REQUIRED ...)`), while Fedora's own `qt6-*` packages are
6.10.x — that mismatch was the original reason this spec bundles Qt rather than
declaring `Requires: qt6-qtbase` etc. and letting the distro's own Qt satisfy them
(the more usual "clean" native-packaging approach, small package, no bundling).

**That requirement turned out to be unnecessary** — verified empirically by building
the entire codebase against Qt 6.10.3 with zero errors — so the root
`CMakeLists.txt` now requires 6.10, which Fedora's system packages already satisfy.
Bundling is kept here anyway, as a **deliberate choice, not a forced one**: it
guarantees the package runs correctly regardless of exactly which Qt 6.10.x/6.11.x
happens to be installed on the target system (and sidesteps the
`qt6-qtdeclarative-devel`/etc. `-devel` packages needing to be present at *build*
time too), at the cost of the hundreds-of-MB package size that's inherent to
bundling a Chromium runtime (via Qt WebEngine) — not something this script does
inefficiently.

**If you'd rather have the smaller, more "native" package now that 6.10 is
enough**: drop the bundling block in `fs-service.spec`'s `%install`, add
`Requires: qt6-qtbase qt6-qtdeclarative qt6-qtwebengine qt6-qtmultimedia
qt6-qtserialport` (verify exact names against `dnf search qt6`), and install the
binary as an ordinary `%{_bindir}` entry with no wrapper. Not done here since it's a
real behavior change (removes the bundling entirely) that should be a deliberate
choice, not a silent side effect of a version-requirement fix.

## What's bundled, and how it was decided

- **Shared libraries** (`/opt/fs_service/lib/`): computed by running `ldd` on the
  actual built `fs_service` binary and keeping whatever resolves under the Qt
  prefix — not a hand-typed guess, so it can't drift out of sync with what the
  binary actually links against.
- **Plugins and QML modules** (`/opt/fs_service/plugins/`, `/opt/fs_service/qml/`):
  Qt loads these via `dlopen()` at runtime, not link time, so `ldd` can't see them —
  the spec copies a curated list of subdirectories matching this project's declared
  Qt components (`find_package(Qt6 ... COMPONENTS ...)` in the root `CMakeLists.txt`)
  and QML imports. **If a future change adds a new Qt module or QML import**, the
  bundled package needs a matching entry added to the `for p in ...`/`for m in ...`
  loops in `fs-service.spec`'s `%install` — a missing one shows up at runtime as a
  "plugin not found" or "module … is not installed" QML error, not a build failure,
  so it's easy to miss without testing the packaged build specifically (not just the
  dev build against a full Qt install).
- **`QtWebEngineProcess` + Chromium resources** (`/opt/fs_service/libexec/`,
  `resources/`, `translations/`): Qt WebEngine's own separate, well-documented
  deployment requirement — these aren't shared libraries or plugins, just files Qt
  WebEngine expects to find relative to itself at a fixed layout, which the wrapper
  script points at via `QTWEBENGINEPROCESS_PATH`/`QTWEBENGINE_RESOURCES_PATH`/
  `QTWEBENGINE_LOCALES_PATH`.

## Known app-level limitations this packaging cannot fix

Two pre-existing behaviors in the app itself don't play well with a "properly
installed" package layout (root-owned `/opt`, no guaranteed writable CWD) — these are
**not** packaging bugs and weren't changed here, since that would mean editing
application code as a side effect of a packaging task:

- **Settings are read from/written to `QCoreApplication::applicationDirPath() +
  "/config.ini"`** (`src/core/application/settings.cpp`) — i.e. next to the compiled
  binary. In this bundled layout that's `/opt/fs_service/bin/`, which a regular user
  can't write to, so settings changes likely won't persist between runs. Fixing this
  properly means changing `Settings` to use `QStandardPaths::AppConfigLocation`
  instead — a real code change, out of scope for a packaging task, flagged here for
  whoever picks it up next.
- **Logs are written to a `logs/` directory relative to the process's current working
  directory** (`main.cpp`). The wrapper script mitigates this by `cd`-ing to
  `$XDG_DATA_HOME/fs_service` (falling back to `~/.local/share/fs_service`) before
  exec-ing the real binary, so logs land somewhere predictable and writable instead
  of scattering wherever the app happened to be launched from — this part *is* fixed,
  at the packaging level, without touching app code.

## Icon

`build_rpm.sh` copies `resources/icon.png` (the same file the runtime window icon
uses, see `docs/claude/app-icon.md`) into the RPM as `fs-service.png`;
`fs-service.spec` installs it to `%{_datadir}/icons/hicolor/256x256/apps/`, which
the `.desktop` file's `Icon=fs-service` resolves against the icon theme. Build
fails loudly (not a silent placeholder) if `resources/icon.png` is missing.

## License field

`fs-service.spec`'s `License:` is currently a placeholder (`Proprietary`) — set it to
whatever this project is actually distributed under before shipping a real package.
