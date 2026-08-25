#!/bin/sh
# Installed as /usr/bin/fs_service_daemon. The real binary + Qt runtime live under
# /opt/fs_service, shared with fs_service itself — the daemon's own Qt dependency
# set (Core/SerialPort/Gui) is a strict subset of what's already bundled there for
# fs_service, so no separate bundle directory is needed. This wrapper points the
# dynamic loader / Qt's own plugin resolution at that bundled tree, then execs the
# real binary with whatever args were passed through.
#
# The daemon needs a --execpath (or positional) argument pointing at the fs_service
# binary to launch once it finds a device — the installed launcher is at
# /usr/bin/fs_service, e.g.:
#   fs_service_daemon --execpath /usr/bin/fs_service
set -e

HERE=/opt/fs_service

export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/plugins"

exec "$HERE/bin/appfs_service_daemon" "$@"
