#!/bin/sh
# Installed as /usr/bin/fs_service — the thing the .desktop entry and PATH actually
# launch. The real Qt binary + bundled Qt runtime live under /opt/fs_service
# (see deploy/linux/README.md for why bundling was necessary instead of depending on
# the distro's own Qt6 packages). This wrapper points the dynamic loader / Qt's own
# plugin and QML resolution at that bundled tree, then execs the real binary.
set -e

HERE=/opt/fs_service

export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/plugins"
export QML2_IMPORT_PATH="$HERE/qml"
export QTWEBENGINEPROCESS_PATH="$HERE/libexec/QtWebEngineProcess"
export QTWEBENGINE_RESOURCES_PATH="$HERE/resources"
export QTWEBENGINE_LOCALES_PATH="$HERE/translations/qtwebengine_locales"

# The app writes its settings file next to its OWN binary
# (QCoreApplication::applicationDirPath()) and a "logs" directory relative to the
# current working directory — neither is fixable from this wrapper (the former is a
# compiled-in path, not env-var-driven; see the README's "Known app-level
# limitations" section). Running from a writable, predictable directory at least
# fixes the logs/ part, and keeps stray files out of wherever the user happened to
# launch this from.
DATA_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/fs_service"
mkdir -p "$DATA_DIR"
cd "$DATA_DIR"

exec "$HERE/bin/fs_service" "$@"
