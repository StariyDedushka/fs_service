# Application icon

## Adding one

Drop a PNG named exactly `resources/icon.png` into the repo. That's the only file
this looks for — no other name or extension is recognized.

**First time**: since the file doesn't exist in the repo by default, adding it
needs a fresh CMake reconfigure (`cmake .` in the build directory, or just
re-opening/reconfiguring the project in Qt Creator) — `qt_add_resources()` needs the
file to exist at CMake *configure* time, not just build time, so a plain rebuild
won't notice a brand-new file. **After that**: replacing `resources/icon.png`
with a different image only needs a rebuild, no reconfigure.

Without the file present, the app builds and runs exactly as before — no build
error, just no custom icon (falls back to the platform's default window icon).

## How it's wired

- `src/ui/CMakeLists.txt`: `if(EXISTS .../resources/icon.png)` guards adding it to
  `ICON_FILES`, which `qt_add_resources()` embeds under `qrc:/resources/icon.png`
  alongside the app's other icon-ish PNGs (`save.png`, `load.png`, etc.) — **not**
  `qrc:/icon.png`. `qt_add_resources()` derives each file's resource path from its
  location relative to the repo root (`../../resources/icon.png` from `src/ui`
  collapses to `resources/icon.png` under the resource tree's `/` prefix), the same
  way `SideBar.qml` already addresses the other PNGs as `"qrc:/resources/save.png"`
  etc. First implementation used `QIcon(":/icon.png")`, which is silently null —
  same failure mode as a missing file, so it went unnoticed until a real
  `resources/icon.png` was added and the icon still didn't show up. Confirmed via
  `QDirIterator(":/", QDirIterator::Subdirectories)` dumped at startup, listing the
  real embedded path.
- `src/core/main.cpp`: `QApplication::setWindowIcon(QIcon(":/resources/icon.png"))`,
  called once at startup right after `setApplicationVersion()`.

## Image format requirements

Must be a format this Qt build (6.11.0, `~/Qt/6.11.0/gcc_64/plugins/imageformats/`)
can actually decode: PNG, JPEG, GIF, ICO, SVG. **Not WebP** — this install has no
`libqwebp` image plugin (only `gif`/`ico`/`jpeg`/`pdf`/`svg` are present), so a WebP
file loads as a silently-null `QIcon` regardless of its `.png` extension — no crash,
no error, just the platform's default icon. This bit the very first real
`resources/icon.png` supplied: it was actually WebP content saved with a `.png`
name (confirmed via `file resources/icon.png` → `RIFF ... Web/P image`), fixed by
losslessly re-decoding and re-saving as real PNG (same pixels, correct container).
No hard size limit, but keep it near a normal icon size (256×256 was used here) —
`QIcon` scales down for display but there's no reason to ship a multi-thousand-pixel
source image for a window/taskbar icon.

## Why C++, not a QML `icon:` property

The first attempt used `icon: "qrc:/icon.png"` directly on `Main.qml`'s root
`Window` — confirmed at runtime (both in this project and in an isolated `qml`
test) that neither `Window` nor `ApplicationWindow` have a scriptable `icon`
property in this Qt version: `Cannot assign to non-existent property "icon"`. This
is a `QtWidgets`-only pattern (`QMainWindow`/`QWidget::setWindowIcon()`) that
doesn't carry over to `QtQuick.Window`/`QtQuick.Controls`. `QApplication::
setWindowIcon()` is the actual, correct mechanism for a `QGuiApplication`-based
app — it sets one icon for every window the app creates (taskbar, alt-tab, window
decoration where the platform shows one), not a per-`Window` QML property.

## Scope

Every icon the application needs derives from the same two committed files,
`resources/icon.png` (the source) and `resources/icon.ico` (a derived copy — see
"Windows .exe icon" below):

- **Runtime window/taskbar icon** (what's visible while the app is running) — see
  "How it's wired" above. `resources/icon.png` directly.
- **Windows `.exe` file's own embedded icon** (what Explorer/taskbar/Alt-Tab/a raw
  file listing show, distinct from the running-window icon above — this is a real
  Win32 PE resource, baked in at compile time, not something `setWindowIcon()`
  touches). `src/core/version.rc.in` gets an `IDI_ICON1 ICON "..."` line
  (substituted by the root `CMakeLists.txt`, `WIN32`-only, `if(EXISTS
  resources/icon.ico)`-guarded) pointing at `resources/icon.ico`. Windows `ICON`
  resources need an actual `.ico` container, not a `qrc`-embedded PNG, so this
  can't reuse the same embedding mechanism as the runtime icon.
  **`resources/icon.ico` is a plain committed asset, not regenerated at build
  time** — no PNG→ICO conversion tool can be assumed present on an arbitrary
  Windows build machine. Regenerate it by hand if `resources/icon.png` is ever
  replaced with a different image:
  ```
  python3 -c "from PIL import Image; Image.open('resources/icon.png').save('resources/icon.ico', sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])"
  ```
  `deploy/windows/fs_service.iss`'s `[Setup]` section also points
  `SetupIconFile=` at the same file, for the installer wizard's own icon and its
  Add/Remove Programs entry (`#if FileExists(...)`-guarded, same
  exists-or-skip pattern). Shortcuts in `[Icons]` need no explicit
  `IconFilename=` — they default to the target exe's own (now correct) icon.
- **Linux `.desktop`/RPM icon** — `deploy/linux/fs-service.desktop`'s
  `Icon=fs-service` resolves against the icon theme
  (`/usr/share/icons/hicolor/256x256/apps/fs-service.png`, matching
  `fs-service.spec`'s install line), which `deploy/linux/build_rpm.sh` populates
  directly from `resources/icon.png` (previously looked for a
  differently-named, nonexistent `resources/app-icon.png` and silently fell back
  to an unrelated toolbar icon — fixed to reference the actual file and fail
  loudly, not silently substitute the wrong image, if it's missing).
