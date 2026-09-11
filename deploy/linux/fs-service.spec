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

# Bundled Qt (+ QXlsx/spdlog) ships private, tightly-version-coupled libraries under
# /opt/fs_service/{lib,plugins,qml} -- rpm's automatic dependency scanner still walks
# every .so's ELF NEEDED/versioned-symbol entries by default and turns them into
# package-level Requires:, even though every one of them is satisfied at runtime
# purely via RPATH ($ORIGIN/../lib), never through the system's RPM dependency
# graph. Two real problems this causes if left on, both confirmed via an actual
# `dnf install` failure (rpmbuild -ba succeeding only means the package built, not
# that its declared dependencies are satisfiable):
# (1) Qt's internal private-API-versioned symbols (e.g.
#     libQt6Core.so.6(Qt_6_PRIVATE_API)) can never be satisfied by any distro
#     package regardless of what's installed -- they're specific to this exact Qt
#     SDK build, not a real system dependency.
# (2) Qt's optional SQL driver plugins (libqsqloci.so/libqsqlmimer.so, never
#     actually used by this app) pull in Oracle/Mimer client libraries as NEEDED,
#     which essentially no Fedora desktop has installed and never will just to run
#     this app.
#
# __requires_exclude_from drops dependency scanning entirely for files under the
# bundled lib/plugins/qml tree -- catches the optional-plugin transitive requires
# (Oracle/Mimer/MySQL/PostgreSQL/ODBC/CUPS/GTK3/etc., all originating from plugin
# files, not from this project's own two binaries). __requires_exclude additionally
# drops any Qt6/QXlsx/spdlog dependency the main binaries (bin/fs_service,
# bin/appfs_service_daemon) reference directly -- those two files still get scanned
# normally otherwise, so genuine system Requires (libc, libGL, libxcb, fontconfig,
# libicu) stay correctly in place.
%global __requires_exclude_from ^/opt/fs_service/(lib|plugins|qml)/.*$
%global __requires_exclude ^lib(Qt6|QXlsx|spdlog)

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
# Shared libraries: computed from the actual built binary's real (transitive)
# dependency tree via ldd, not hand-guessed -- this is the part most likely to
# silently miss something if done by hand, so it isn't. LD_LIBRARY_PATH is set
# explicitly here, not left to ldd's default resolution: at this point in
# %install the binary hasn't been installed to /opt/fs_service yet ($ORIGIN/../lib
# resolves to nothing useful pre-install), so plain ldd falls through to whatever
# the BUILD MACHINE's own standard library search path finds instead -- on any
# build machine that happens to already have a system Qt6 installed (this one
# included), ldd silently resolved every Qt library against THAT instead of the
# bundled SDK, so the old grep filter (looking for %{qt_prefix}/lib/) matched
# nothing and %{buildroot}/opt/fs_service/lib ended up completely empty -- a
# clean-looking, successful build that would crash on launch with a Qt ABI
# mismatch (or "cannot open shared object file" with no system Qt at all).
# Confirmed directly against a real build, not just inferred. Forcing
# LD_LIBRARY_PATH to the bundled Qt tree makes ldd resolve (and therefore list,
# recursively -- this is what makes it pick up transitive dependencies an
# objdump-only NEEDED scan of just this one binary would miss, e.g. libraries only
# needed by another bundled Qt library rather than directly by this binary)
# against the right tree, matching exactly what $ORIGIN/../lib will actually
# resolve to once genuinely installed.
mkdir -p %{buildroot}/opt/fs_service/lib
LD_LIBRARY_PATH=%{qt_prefix}/lib ldd %{_vpath_builddir}/fs_service-%{version} | awk '{print $3}' | grep -E "^%{qt_prefix}/lib/" | while read -r lib; do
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

# The two ldd passes above only see fs_service/appfs_service_daemon's own
# (transitive) link-time dependency graph -- but Qt's hardened build flags
# include -Wl,--as-needed, which drops a direct NEEDED entry for any Qt module
# neither binary's own object code references a symbol from directly, even if
# that module IS genuinely needed at runtime by one of the plugin/qml .so files
# just copied above (dlopen()'d by Qt's plugin loader, not linked at build time
# at all -- e.g. the QtMultimedia QML plugin needs libQt6Multimedia.so.6, but
# fs_service's own code never calls a QtMultimedia C++ symbol directly, only
# uses it via a "SoundEffect {}" QML item, so that direct NEEDED entry silently
# disappeared under --as-needed even though the library is used every bit as
# genuinely as the ones ldd did catch). Confirmed directly against a real
# --noclean rpmbuild run, not just inferred. Same LD_LIBRARY_PATH-forced
# resolution as the earlier two passes, now also over every plugin/qml .so file
# -- picks up whatever those need that the main binaries' own scan didn't.
find %{buildroot}/opt/fs_service/plugins %{buildroot}/opt/fs_service/qml -name '*.so' -print0 | \
while IFS= read -r -d '' pluginlib; do
    LD_LIBRARY_PATH=%{qt_prefix}/lib ldd "$pluginlib" 2>/dev/null | awk '{print $3}' | grep -E "^%{qt_prefix}/lib/" | while read -r lib; do
        cp -Ln "$lib" %{buildroot}/opt/fs_service/lib/
    done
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
# that — same "not hand-guessed" reasoning, and same LD_LIBRARY_PATH-forced
# resolution, as the fs_service pass above. Any lib already copied above is just
# skipped (cp -Ln onto an existing file is a no-op here since the target names are
# identical).
LD_LIBRARY_PATH=%{qt_prefix}/lib ldd %{_vpath_builddir}/fs_service_daemon/appfs_service_daemon | awk '{print $3}' | grep -E "^%{qt_prefix}/lib/" | while read -r lib; do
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
