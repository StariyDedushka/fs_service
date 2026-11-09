#!/usr/bin/env bash
# deploy/linux/build_rpm.sh — builds an .rpm package for fs_service.
#
# Usage: deploy/linux/build_rpm.sh
QT_PREFIX=~/Qt/6.11.0/gcc_64
#           (auto-detected from `qmake6`/`qmake` on PATH otherwise — the system
#           qt6-qtbase package's /usr works fine too, see README.md)
#
# See deploy/linux/README.md for what this actually produces and its known
# limitations (bundled-Qt package size, the app's config.ini/logs path caveats).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
cd "$PROJECT_ROOT"

# --- Prerequisites ---
for tool in rpmbuild ldd desktop-file-validate; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "ERROR: required tool '$tool' not found." >&2
        echo "  Fedora: sudo dnf install rpm-build desktop-file-utils" >&2
        exit 1
    fi
done

# --- Locate a Qt install to bundle ---
if [ -z "${QT_PREFIX:-}" ]; then
    QMAKE_BIN="$(command -v qmake6 2>/dev/null || command -v qmake 2>/dev/null || true)"
    if [ -z "$QMAKE_BIN" ]; then
        echo "ERROR: no Qt install found. Set QT_PREFIX=/path/to/qt/install or put qmake6/qmake on PATH." >&2
        exit 1
    fi
    QT_PREFIX="$("$QMAKE_BIN" -query QT_INSTALL_PREFIX)"
fi
QT_VERSION="$("$QT_PREFIX/bin/qmake6" -query QT_VERSION 2>/dev/null || "$QT_PREFIX/bin/qmake" -query QT_VERSION)"
echo "Using Qt $QT_VERSION at $QT_PREFIX"
QT_MINOR="$(echo "$QT_VERSION" | awk -F. '{print $2}')"
if [ "$(echo "$QT_VERSION" | cut -d. -f1)" != "6" ] || [ -z "$QT_MINOR" ] || [ "$QT_MINOR" -lt 10 ]; then
    echo "ERROR: project requires Qt 6.10 or newer (find_package(Qt6 6.10 REQUIRED ...)) — found $QT_VERSION." >&2
    exit 1
fi

# --- Version + dirty-tree check ---
# Read from the same single-source-of-truth VERSION file CMakeLists.txt itself
# reads (see its own comment on this) -- not parsed out of CMakeLists.txt's
# project() call, which no longer has the literal version number in it.
APP_VERSION="$(tr -d '[:space:]' < "$PROJECT_ROOT/VERSION")"
NAME="fs-service"

if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    if [ -n "$(git status --porcelain)" ]; then
        echo "WARNING: uncommitted changes present — the RPM is built from the last commit" >&2
        echo "  (git archive HEAD), NOT your working tree. Commit first if you want them included." >&2
    fi
fi

# --- Stage rpmbuild tree ---
RPMBUILD_ROOT="${RPMBUILD_ROOT:-$HOME/rpmbuild}"
mkdir -p "$RPMBUILD_ROOT"/{SOURCES,SPECS,BUILD,RPMS,SRPMS,BUILDROOT}

TARBALL="$RPMBUILD_ROOT/SOURCES/${NAME}-${APP_VERSION}.tar.gz"
if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    git archive --format=tar.gz --prefix="${NAME}-${APP_VERSION}/" -o "$TARBALL" HEAD
else
    tar --transform "s,^,${NAME}-${APP_VERSION}/," -czf "$TARBALL" \
        --exclude=build --exclude=.git --exclude=deploy -C "$PROJECT_ROOT" .
fi

cp "$SCRIPT_DIR/fs-service.spec" "$RPMBUILD_ROOT/SPECS/"
cp "$SCRIPT_DIR/fs-service.desktop" "$RPMBUILD_ROOT/SOURCES/"
cp "$SCRIPT_DIR/fs-service-wrapper.sh" "$RPMBUILD_ROOT/SOURCES/"

if [ -f "$PROJECT_ROOT/resources/icon.png" ]; then
    cp "$PROJECT_ROOT/resources/icon.png" "$RPMBUILD_ROOT/SOURCES/fs-service.png"
else
    echo "ERROR: no app icon at resources/icon.png -- see docs/claude/app-icon.md." >&2
    exit 1
fi

# --- fs_service_daemon launcher wrapper ---
# The daemon itself is part of this repo (daemon/) and is built by the same
# %cmake/%cmake_build pass further below -- there is no separate source tarball or
# sibling checkout to assemble any more. Only its /usr/bin launcher wrapper, which
# points the dynamic loader at the bundled Qt libs and execs the real binary, is an
# extra SOURCE file.
cp "$SCRIPT_DIR/fs-service-daemon-wrapper.sh" "$RPMBUILD_ROOT/SOURCES/"

# --- Build ---
rpmbuild -ba "$RPMBUILD_ROOT/SPECS/fs-service.spec" \
    --define "_topdir $RPMBUILD_ROOT" \
    --define "qt_prefix $QT_PREFIX" \
    --define "app_version $APP_VERSION"

echo
echo "Done. RPM(s):"
find "$RPMBUILD_ROOT/RPMS" -name "${NAME}-${APP_VERSION}*.rpm"
