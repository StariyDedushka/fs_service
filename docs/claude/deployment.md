# Deployment — GUI and daemon runtime dependencies

## The daemon's "QtCore/QtSerialPort missing" bug — root cause and fix

Not a code bug. Neither `CMakeLists.txt` (daemon's or root) set any RPATH property,
and `fs-service.spec`'s `%install` does a raw `install -Dm755` copy of the built
binary rather than `cmake --install`, so CMake's install-time RPATH rewrite never ran.
**Empirically confirmed** on the dev machine via `readelf`/`ldd`: the built
`appfs_service_daemon`'s RUNPATH was baked to the *build machine's own* Qt install
path (e.g. `/home/user/Qt/6.11.0/gcc_64/lib`) — meaningless on any other machine. The
only thing that made the bundled `/opt/fs_service/lib` resolve at runtime was
`LD_LIBRARY_PATH`, set exclusively by `deploy/linux/fs-service-daemon-wrapper.sh`
(installed as `/usr/bin/fs_service_daemon`). Anything bypassing that wrapper — a
systemd unit, a Windows Run-key entry, direct invocation, or (before this fix) a
naively-implemented OS autostart mechanism — reproduced the exact reported symptom.

**Fix** (`CMakeLists.txt`, both `appfs_service_daemon` and `fs_service` targets, for
consistency):
```cmake
set_target_properties(<target> PROPERTIES
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "$ORIGIN/../lib"
)
```
`BUILD_WITH_INSTALL_RPATH TRUE` applies this to the build-tree binary directly, so the
`.spec`'s existing raw-copy install keeps working unchanged — it just now copies a
binary that already carries the correct, relocatable RPATH. `$ORIGIN/../lib` resolves
to `/opt/fs_service/lib` relative to the binary's install location, exactly where the
`.spec`'s `ldd`-computed shared-library pass already places the Qt libraries. Purely
additive to the existing wrapper (`LD_LIBRARY_PATH`, when set, is still consulted
first by the dynamic loader) — the wrapper-based launch is completely unaffected; this
just makes the raw binary correct too if launched directly, which matters for the new
OS-level autostart entries (`autostart.md`) — they point at the wrapper regardless,
but this removes the RPATH gap as a latent trap for any future launch path.

**Verified end-to-end on this machine**: staged the built binary + its `ldd`-resolved
Qt shared libraries into a simulated `/opt/fs_service`-style `bin/`+`lib/` layout,
then ran the binary directly with `LD_LIBRARY_PATH` unset — it started without any
missing-library error (confirmed via `readelf -d ... | grep RUNPATH` showing
`$ORIGIN/../lib`, plus the actual run).

**Windows note**: RPATH/RUNPATH is an ELF-only concept — a no-op on the Windows build,
which already resolves DLLs from the exe's own directory via `windeployqt`'s flat
staging. If a Windows "missing Qt library" report has a different cause (wrong
install location, a stray shortcut/Run-key pointing at a copied-out exe,
`windeployqt` silently failing for the daemon specifically), that needs a real
Windows machine to diagnose — not assumed fixed by this change.

## GUI (`fs_service`) dependency tree

Same underlying RPATH gap as the daemon, same fix applied for consistency — but the
GUI never surfaced this symptom in practice because its `.desktop` entry always
resolves through its own wrapper (`/usr/bin/fs_service`), same shape as the daemon's.

## Linux wrapper mechanism (unchanged, still the primary launch path)

`deploy/linux/fs-service-daemon-wrapper.sh` and `.../fs-service-wrapper.sh`: set
`LD_LIBRARY_PATH`/`QT_PLUGIN_PATH` to the bundled `/opt/fs_service/{lib,plugins}`,
then `exec` the real binary. Installed as `/usr/bin/fs_service_daemon` and
`/usr/bin/fs_service` respectively — this is what a `.desktop` `Exec=` line, a PATH
lookup, or the new autostart `.desktop`/registry entry should always target, never
the raw `/opt/fs_service/bin/...` binary.

## Windows staging (`build_installer.ps1`)

Separate `windeployqt` passes for `fs_service.exe` (now versioned, see
`versioning.md`) and `appfs_service_daemon.exe` — the daemon links a smaller Qt
module set (Core/SerialPort/Gui only), so its own dependency walk can surface files
the GUI's pass alone wouldn't stage. Both land in the same flat `deploy-stage`/`{app}`
directory, which is also why the Windows install needs no RPATH-equivalent: DLLs
resolve from the exe's own directory by default.

## What's verified where

- Linux: RPATH fix and wrapper-unaffected verified on this machine (see above).
- Windows: not verifiable in this environment (no Windows machine, no
  `windeployqt`/ISCC installed here) — needs a real Windows 10 and Windows 11 check.
