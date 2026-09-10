# fs-service.spec — see deploy/linux/README.md for the full rationale.
#
# This package bundles its own copy of the Qt runtime under /opt/fs_service rather
# than depending on the distro's qt6-* packages, for portability/certainty — the
# project itself only requires Qt 6.10+ (find_package(Qt6 6.10 REQUIRED ...)), which
# Fedora's own qt6-* packages already satisfy, so depending on them instead is a
# legitimate, smaller alternative if you'd rather not bundle (see README.md).
# %{qt_prefix} must point at a Qt 6.10+ install tree (bin/, lib/, plugins/, qml/,
# libexec/, resources/, translations/) — build_rpm.sh passes this via --define and
# auto-detects it from `qmake6`/`qmake` on PATH, or QT_PREFIX in the environment.
%{!?qt_prefix: %global qt_prefix /usr}

Name:           fs-service
Version:        %{?app_version}%{!?app_version:1.0}
Release:        1%{?dist}
Summary:        Configuration and reporting tool for TMFC 102/212/SI-3K data loggers

# TODO: set the actual license this project is distributed under.
License:        Proprietary
URL:            https://example.invalid/fs_service
Source0:        %{name}-%{version}.tar.gz
Source1:        fs-service.desktop
Source2:        fs-service.png
Source3:        fs-service-wrapper.sh
# fs_service_daemon is a separate, sibling-directory project (see the root
# CMakeLists.txt's add_subdirectory(../fs_service_daemon ...)) — optional, only
# declared/packaged when build_rpm.sh actually found that checkout and passed
# --define "with_daemon 1". See deploy/linux/README.md.
%if 0%{?with_daemon}
Source4:        fs_service_daemon.tar.gz
Source5:        fs-service-daemon-wrapper.sh
%endif

BuildRequires:  cmake >= 3.16
BuildRequires:  gcc-c++
BuildRequires:  mold
BuildRequires:  desktop-file-utils
# NOTE: this build fetches spdlog and QXlsx via CMake FetchContent at configure time
# (see the root CMakeLists.txt) — it needs network access during %build. That means
# it will NOT work under an isolated/offline mock or koji build. Run this directly
# on a machine with internet access, or vendor those two dependencies first if you
# need a fully offline/reproducible build.

# Runtime deps NOT declared here on purpose: the Qt runtime is bundled (see
# above), so this package doesn't need qt6-qtbase etc. installed system-wide. It
# does still need whatever base X11/Wayland libraries Qt itself dynamically loads at
# the OS level (libGL, fontconfig, etc.) — these are near-universally present on any
# desktop Fedora install already, so not enumerated explicitly here.

%description
fs_service configures 102/212/SI-3K temperature/humidity data-logger devices over a
serial connection or SD card, and generates PDF/XLSX reports from the collected data.

This package bundles its own Qt runtime (see the top of this spec file) rather
than relying on system Qt packages.

%prep
%autosetup
# Extracted as a sibling of this source tree (not nested inside it), matching the
# exact relative path the root CMakeLists.txt's add_subdirectory(../fs_service_daemon
# ...) expects — %{SOURCE4}'s tarball already has "fs_service_daemon/" as its own
# top-level directory, so extracting into ".." lands it exactly there.
%if 0%{?with_daemon}
tar -xzf %{SOURCE4} -C ..
%endif

%build
# FS_SERVICE_DEV_RPATH=OFF: without it, the built binaries' RPATH bakes in this
# build machine's own Qt SDK path (%{qt_prefix}) alongside the portable
# $ORIGIN/../lib entry -- meaningless on an installed system and rejected outright
# by check-rpaths below (%install) as an "invalid runpath". See CMakeLists.txt's
# own comment on this option for the dev-convenience it disables here.
%cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=%{qt_prefix} -DFS_SERVICE_DEV_RPATH=OFF
%cmake_build

%install
# --- The application binary itself ---
# The built exe is versioned (fs_service-%{version}, see the root CMakeLists.txt's
# OUTPUT_NAME) -- renamed to a fixed name on install here, matching Linux convention
# (the version lives in the package name/Version: tag, not the installed binary
# name) and what the wrapper scripts already assume (exec "$HERE/bin/fs_service").
install -Dm755 %{_vpath_builddir}/fs_service-%{version} %{buildroot}/opt/fs_service/bin/fs_service

# --- Launcher wrapper (this is what ends up on PATH / what the .desktop Exec= runs) ---
install -Dm755 %{SOURCE3} %{buildroot}%{_bindir}/fs_service

# --- Desktop entry + icon ---
install -Dm644 %{SOURCE1} %{buildroot}%{_datadir}/applications/fs-service.desktop
install -Dm644 %{SOURCE2} %{buildroot}%{_datadir}/icons/hicolor/256x256/apps/fs-service.png
desktop-file-validate %{buildroot}%{_datadir}/applications/fs-service.desktop

# --- Bundled Qt runtime ---
# Shared libraries: computed from the actual built binary's real dependency tree via
# ldd, not hand-guessed — this is the part most likely to silently miss something if
# done by hand, so it isn't. This picks up every .so the binary (transitively) links
# against that lives under %{qt_prefix} (Qt's own libs) — system libc/libstdc++/etc.
# are deliberately left off the distro, same as any other native package.
mkdir -p %{buildroot}/opt/fs_service/lib
ldd %{_vpath_builddir}/fs_service-%{version} | awk '{print $3}' | grep -E "^%{qt_prefix}/lib/" | while read -r lib; do
    cp -Ln "$lib" %{buildroot}/opt/fs_service/lib/
done

# Plugins and QML modules aren't linked at build time (Qt dlopen()s them at
# runtime), so ldd can't find them — this is a curated list matching the Qt
# components this app actually declares (root CMakeLists.txt's find_package(Qt6 ...
# COMPONENTS ...) plus its QML imports). If a future feature adds a new Qt module,
# add its plugin/qml subdirectory here too — a missing one shows up at runtime as a
# "plugin not found" / "module not found" QML error, not a build failure.
mkdir -p %{buildroot}/opt/fs_service/plugins
for p in platforms platforminputcontexts platformthemes iconengines imageformats \
         tls multimedia sqldrivers networkinformation position printsupport \
         generic xcbglintegrations wayland-decoration-client \
         wayland-graphics-integration-client wayland-shell-integration; do
    if [ -d "%{qt_prefix}/plugins/$p" ]; then
        cp -aL "%{qt_prefix}/plugins/$p" %{buildroot}/opt/fs_service/plugins/
    fi
done

mkdir -p %{buildroot}/opt/fs_service/qml
for m in QtCore QtMultimedia QtNetwork QtPositioning QtQml QtQuick QtWebChannel \
         QtWebEngine QML Qt; do
    if [ -d "%{qt_prefix}/qml/$m" ]; then
        cp -aL "%{qt_prefix}/qml/$m" %{buildroot}/opt/fs_service/qml/
    fi
done

# QtWebEngineProcess + its Chromium resources — not shared libraries, not plugins,
# their own separate deployment requirement documented by Qt WebEngine.
mkdir -p %{buildroot}/opt/fs_service/libexec
cp -aL %{qt_prefix}/libexec/QtWebEngineProcess %{buildroot}/opt/fs_service/libexec/
cp -a %{qt_prefix}/resources %{buildroot}/opt/fs_service/resources
cp -a %{qt_prefix}/translations %{buildroot}/opt/fs_service/translations

%if 0%{?with_daemon}
# --- fs_service_daemon binary + launcher wrapper ---
install -Dm755 %{_vpath_builddir}/fs_service_daemon/appfs_service_daemon %{buildroot}/opt/fs_service/bin/appfs_service_daemon
install -Dm755 %{SOURCE5} %{buildroot}%{_bindir}/fs_service_daemon

# Its Qt dependency set (Core/SerialPort/Gui) is a strict subset of fs_service's own
# (already bundled above), but re-run ldd against it anyway rather than assuming
# that — same "not hand-guessed" reasoning as the fs_service pass above. Any lib
# already copied above is just skipped (cp -Ln onto an existing file is a no-op here
# since the target names are identical).
ldd %{_vpath_builddir}/fs_service_daemon/appfs_service_daemon | awk '{print $3}' | grep -E "^%{qt_prefix}/lib/" | while read -r lib; do
    cp -Ln "$lib" %{buildroot}/opt/fs_service/lib/
done
%endif

%files
/opt/fs_service/
%{_bindir}/fs_service
%{_datadir}/applications/fs-service.desktop
%{_datadir}/icons/hicolor/256x256/apps/fs-service.png
%if 0%{?with_daemon}
%{_bindir}/fs_service_daemon
%endif

%changelog
* Thu Sep 10 2026 fs_corp <fs_corp@example.invalid> - 0.1-1
- Initial packaging.
