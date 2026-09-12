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

# --- fs_service_daemon: optional, sibling-directory project ---
# Mirrors the same optional-inclusion pattern as the root CMakeLists.txt's
# add_subdirectory(../fs_service_daemon ...) and the Windows installer script:
# bundled automatically if the sibling checkout is present, skipped (not an error)
# otherwise. Packaged from its last commit (git archive HEAD), same reproducibility
# rationale — and same caveat — as fs_service's own tarball above: an uncommitted
# working tree there won't be reflected in the RPM unless committed first.
DAEMON_DIR="$PROJECT_ROOT/../fs_service_daemon"
WITH_DAEMON=0
if [ -f "$DAEMON_DIR/CMakeLists.txt" ]; then
    WITH_DAEMON=1
    if git -C "$DAEMON_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        if [ -n "$(git -C "$DAEMON_DIR" status --porcelain)" ]; then
            echo "WARNING: fs_service_daemon has uncommitted changes — it will be packaged" >&2
            echo "  from its last commit (git archive HEAD), NOT its working tree. Commit" >&2
            echo "  first if you want them included." >&2
        fi
        git -C "$DAEMON_DIR" archive --format=tar.gz --prefix="fs_service_daemon/" \
            -o "$RPMBUILD_ROOT/SOURCES/fs_service_daemon.tar.gz" HEAD
    else
        tar --transform "s,^,fs_service_daemon/," -czf "$RPMBUILD_ROOT/SOURCES/fs_service_daemon.tar.gz" \
            --exclude=build -C "$DAEMON_DIR" .
    fi
    cp "$SCRIPT_DIR/fs-service-daemon-wrapper.sh" "$RPMBUILD_ROOT/SOURCES/"
    echo "Bundling fs_service_daemon (found at $DAEMON_DIR)"
else
    echo "NOTE: fs_service_daemon not found at $DAEMON_DIR — packaging fs_service alone." >&2
fi

# --- Build ---
rpmbuild -ba "$RPMBUILD_ROOT/SPECS/fs-service.spec" \
    --define "_topdir $RPMBUILD_ROOT" \
    --define "qt_prefix $QT_PREFIX" \
    --define "app_version $APP_VERSION" \
    --define "with_daemon $WITH_DAEMON"

echo
echo "Done. RPM(s):"
find "$RPMBUILD_ROOT/RPMS" -name "${NAME}-${APP_VERSION}*.rpm"
