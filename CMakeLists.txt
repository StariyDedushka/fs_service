cmake_minimum_required(VERSION 3.16)

# Single source of truth for the app version: the plain-text VERSION file at the
# repo root -- edit that one line (no CMake syntax to worry about, no quotes/
# parens), not this project() call. Every other consumer reads the same file
# directly instead of parsing this line: deploy/linux/build_rpm.sh (RPM Version:
# tag) and deploy/windows/build_installer.ps1 (installer version) both used to
# regex out the number from this exact project(... VERSION ...) call, which broke
# the moment the version stopped being a literal here. See VERSION and
# docs/claude/versioning.md.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" FS_SERVICE_VERSION LIMIT_COUNT 1)

project(fs_service VERSION ${FS_SERVICE_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Parallel build: MSVC's cl.exe gets /MP so the translation units of ONE target are
# compiled concurrently; the second half of the story is `cmake --build --parallel
# <N>` (MSBuild /m), which every release build here uses to run independent targets
# -- and their link steps -- concurrently. Without /MP, /m alone still serializes the
# per-target compile of e.g. the reports library. GCC/Clang are parallelized by make/
# ninja -j only, so this is MSVC-specific.
if(MSVC)
    add_compile_options(/MP)
endif()

# Lowered from 6.11 to 6.10: nothing in this codebase actually needs a 6.11-only
# API — verified empirically by building the entire project (every .cpp and every
# .qml file) against Qt 6.10.3 with zero errors. 6.11 was just whatever happened to
# be installed on the machine this project was originally developed on, not a real
# requirement — keeping it pinned to 6.11 needlessly blocked building against Qt
# 6.10.x installs (e.g. Fedora's own qt6-* packages, or any Windows machine that
# hasn't/can't install 6.11 specifically).
find_package(Qt6 6.10 REQUIRED COMPONENTS Quick QuickControls2 Qml Core PrintSupport SerialPort Gui WebEngineQuick Multimedia WebChannel Sql GuiPrivate)

qt_standard_project_setup(REQUIRES 6.10)

# Second RPATH entry (alongside $ORIGIN/../lib below) pointing at the actual Qt lib
# dir used for this build -- $ORIGIN/../lib only resolves in the installed layout
# (deploy/linux/fs-service.spec's bundled /opt/fs_service/lib), not in the raw build
# tree, so running the just-built binary directly (Qt Creator's Run button, or `./
# fs_service-X.Y` from the build dir) used to fall through to the system's own,
# usually older/incompatible Qt6Core instead -- "version Qt_6.11 not found" et al.
# Purely additive: the loader tries RUNPATH entries in order and uses whichever
# exists on disk, so the installed layout is completely unaffected by this.
#
# Gated behind FS_SERVICE_DEV_RPATH (below) rather than always added: baking this
# build machine's own Qt SDK path into a *packaged/distributed* binary's RPATH is
# meaningless on an end user's machine and fails Fedora's check-rpaths packaging QA
# gate outright ("invalid runpath ... /home/.../Qt/6.11.0/gcc_64/lib") -- confirmed
# via a real `rpmbuild` run. deploy/linux/build_rpm.sh passes
# -DFS_SERVICE_DEV_RPATH=OFF for exactly this reason.
option(FS_SERVICE_DEV_RPATH
    "Add a second RPATH entry pointing at this build's Qt SDK, so the raw build-tree binary runs without LD_LIBRARY_PATH set (Qt Creator's Run button, ./fs_service-X.Y from the build dir). Must be OFF for packaged/distributed builds (RPM/DEB/installer)."
    ON)
get_filename_component(FS_SERVICE_QT_LIB_DIR "${Qt6_DIR}/../.." ABSOLUTE)
if(FS_SERVICE_DEV_RPATH)
    set(FS_SERVICE_INSTALL_RPATH "$ORIGIN/../lib;${FS_SERVICE_QT_LIB_DIR}")
else()
    set(FS_SERVICE_INSTALL_RPATH "$ORIGIN/../lib")
endif()

# Single source of truth for the app version is this file's project(... VERSION ...)
# call above -- generates a version.h that main.cpp feeds into
# QApplication::setApplicationVersion(), which ApplicationContext.appVersion then
# exposes to QML (UI footer, window title). See docs/claude/versioning.md.
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
    @ONLY
)

# Windows executable metadata (ProductVersion/FileVersion/ProductName, visible in
# Explorer's file Properties dialog) -- meaningless on other platforms, so the .rc
# is only generated/compiled in under WIN32.
if(WIN32)
    # The exe's own embedded icon -- see version.rc.in's comment on
    # @FS_SERVICE_ICON_RC_LINE@. resources/icon.ico is a plain committed asset (not
    # regenerated at build time -- can't assume any PNG->ICO conversion tool is
    # present on an arbitrary Windows build machine), so it just needs to exist in
    # the repo; regenerate it by hand if resources/icon.png is ever replaced with a
    # different image (see docs/claude/app-icon.md for the exact command).
    set(FS_SERVICE_ICON_RC_LINE "")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.ico")
        set(FS_SERVICE_ICON_RC_LINE "IDI_ICON1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.ico\"")
    endif()
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/version.rc.in
        ${CMAKE_CURRENT_BINARY_DIR}/generated/version.rc
        @ONLY
    )
endif()

# Fetched before the add_subdirectory() calls below, not after: src/utils and
# src/services/reports link spdlog::spdlog / QXlsx::QXlsx respectively, and while
# CMake can sometimes resolve a target_link_libraries() reference to a target
# defined later in the same configure pass, that forward-reference isn't reliable
# here in practice (confirmed: QXlsx::QXlsx failed to resolve with the previous
# ordering, "target was not found", while spdlog::spdlog happened to work — not a
# real difference between the two, just a fragile ordering dependency not worth
# relying on for either). Defining both targets first removes the ambiguity
# entirely.
include(FetchContent)

# Forces spdlog/QXlsx (fetched below) to build static regardless of the ambient
# BUILD_SHARED_LIBS -- which is unset (defaults static) for this project's own
# local/desktop builds, but which Fedora's RPM %cmake macro explicitly sets ON.
# Under that ON setting, spdlog/QXlsx silently became .so files that
# deploy/linux/fs-service.spec's %install step (which only bundles libraries found
# under the Qt prefix) never actually copies into the package -- the app would
# crash on launch with "cannot open shared object file" despite a clean, successful
# rpmbuild. Confirmed via a real rpm -qlp/--requires pass after a full rpmbuild,
# not just a successful build. Deliberately NOT set globally via a spec-level
# -DBUILD_SHARED_LIBS=OFF instead: that affects find_package(Qt6 ...) too (called
# above, before this point), and Qt's own CMake config is sensitive to it -- it
# fell back to an unrelated, incomplete system Qt install instead of honoring
# CMAKE_PREFIX_PATH. Scoped to exactly these two FetchContent calls and restored
# right after, so Qt itself (already found) and anything else in this project stay
# on the ambient flag.
set(FS_SERVICE_SAVED_BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS})
set(BUILD_SHARED_LIBS OFF)

# include/ is gitignored and not part of any source tarball (RPM/DEB packaging,
# `git archive`, a fresh clone) -- a manually vendored include/spdlog/ only ever
# helps the one machine that happens to have it sitting there already. Real builds
# (this one included, previously silently broken by a since-removed
# FETCHCONTENT_FULLY_DISCONNECTED override that made FetchContent_MakeAvailable()
# below a silent no-op) need the actual network fetch. The local copy is still
# honored as a fast/offline path when present, matching the RPM spec's own
# documented "needs network access during %build" expectation for anyone without
# a pre-vendored copy.
if(EXISTS "${CMAKE_SOURCE_DIR}/include/spdlog/CMakeLists.txt")
    add_subdirectory(include/spdlog)
else()
    FetchContent_Declare(
      spdlog
      GIT_REPOSITORY https://github.com/gabime/spdlog.git
      GIT_TAG        v1.15.0
    )
    FetchContent_MakeAvailable(spdlog)
endif()

FetchContent_Declare(
    QXlsx
    GIT_REPOSITORY https://github.com/QtExcel/QXlsx.git
    GIT_TAG        v1.5.0
    # The QXlsx repo has no CMakeLists.txt at its root — the actual buildable CMake
    # project is nested in a QXlsx/ subdirectory. Without this, FetchContent_MakeAvailable
    # silently tries (and fails, with no CMakeLists.txt found) to add_subdirectory()
    # the repo root instead, so QXlsx::QXlsx never gets defined — no error, just a
    # target that quietly doesn't exist. This was never working; it's very likely
    # why someone worked around it with a hardcoded path to a separately, manually
    # pre-built libQXlsx.a in the first place (see src/services/reports/CMakeLists.txt).
    SOURCE_SUBDIR  QXlsx
)

# # Отключаем сборку примеров и тестов, если они есть, чтобы ускорить сборку
set(QXLSX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QXLSX_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(QXlsx)

# Restore -- everything from here on (this project's own targets) follows the
# ambient BUILD_SHARED_LIBS again, unaffected by the override above.
set(BUILD_SHARED_LIBS ${FS_SERVICE_SAVED_BUILD_SHARED_LIBS})

add_subdirectory(src/utils)
add_subdirectory(src/core)
add_subdirectory(src/services)
add_subdirectory(src/services/serial)
add_subdirectory(src/services/reports)
add_subdirectory(src/services/storage)
add_subdirectory(src/ui)

# On by default -- BUILD_TESTING is the standard CMake/CTest convention name, so
# this composes with any existing tooling that already knows to pass
# -DBUILD_TESTING=OFF without needing a project-specific flag name.
option(BUILD_TESTING "Build unit tests (ctest)" ON)
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

# The companion daemon (device watcher that launches the GUI) lives in this repo
# under daemon/ and is always built here -- one configure/build pass produces both
# fs_service and appfs_service_daemon, and the two ship in the same installer/RPM
# under the same VERSION tag. It cannot be built on its own: it links the `utils`
# library defined by src/utils above. See docs/claude/architecture.md.
#
# The explicit BINARY_DIR keeps the historical "fs_service_daemon" build directory
# name, which deploy/linux/fs-service.spec's %{_vpath_builddir}/fs_service_daemon/...
# install path relies on.
add_subdirectory(daemon ${CMAKE_CURRENT_BINARY_DIR}/fs_service_daemon)

# Создаем исполняемый файл
qt_add_executable(${PROJECT_NAME}
    src/core/main.cpp
)
if(WIN32)
    target_sources(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated/version.rc)
endif()

# -fuse-ld=mold and -pipe are GCC/Clang-only flags — unconditionally passing them
# breaks an MSVC build (cl.exe/link.exe don't understand either), so both are gated
# behind NOT MSVC rather than NOT WIN32: a MinGW-w64 toolchain on Windows still
# understands them fine, only MSVC needs to be excluded.
if(NOT MSVC)
    # Passed as a native compiler-driver flag, NOT wrapped in "LINKER:" (which
    # becomes -Wl,-fuse-ld=mold) -- Fedora's rpmbuild hardened-ld-errors macro only
    # skips injecting -Wl,--error-rwx-segments/--error-execstack when it sees a
    # literal -fuse-ld= argument on the gcc command line (its self_spec pattern is
    # %{!fuse-ld*:...}); wrapped in -Wl, that pattern never matches, so those two
    # flags got injected unconditionally and made the link fail outright against
    # this mold version ("unknown command line option: --error-rwx-segments").
    # Confirmed via a real `rpmbuild` run.
    target_link_options(${PROJECT_NAME} PRIVATE "-fuse-ld=mold")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pipe")
endif()
find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
    message(STATUS "Using ccache for builds")
endif()

# Устанавливаем свойства для правильной работы в Qt Creator
set_target_properties(${PROJECT_NAME} PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
    AUTOGEN_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR}/fs_service_autogen
    # Same relocatable-RPATH fix as appfs_service_daemon (see daemon/CMakeLists.txt
    # for why) -- purely additive, its existing wrapper-based launch
    # is unaffected, this just makes the raw binary correct too if ever launched
    # directly (e.g. by an OS-level autostart entry). Second entry
    # (FS_SERVICE_QT_LIB_DIR, set above) is what makes running the raw build-tree
    # binary directly -- Qt Creator's Run button, `./fs_service-X.Y` from the build
    # dir -- resolve against the correct Qt install without needing LD_LIBRARY_PATH
    # set manually; $ORIGIN/../lib doesn't exist there, so the loader falls through
    # to this second entry.
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "${FS_SERVICE_INSTALL_RPATH}"
    # Executable filename carries the version (e.g. fs_service-1.0[.exe]) so it's
    # visible without opening the app -- deploy/linux/fs-service.spec renames on
    # install to a fixed name (Linux convention: the version lives in the package
    # name), deploy/windows/build_installer.ps1 keeps this versioned name through to
    # the installed exe (Windows convention: see docs/claude/versioning.md).
    OUTPUT_NAME "fs_service-${PROJECT_VERSION}"
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
    services
    core
    utils
    ui
    Qt6::QuickControls2

)

# Из-за проблем с путями в Qt6 нужно явно указать эти пути для некоторых модулей
target_include_directories(${PROJECT_NAME} PRIVATE
    ${Qt6Core_INCLUDE_DIRS}
    ${Qt6Gui_INCLUDE_DIRS}
    ${Qt6PrintSupport_INCLUDE_DIRS}
    ${Qt6SerialPort_INCLUDE_DIRS}
)


# Копирование INI файла
configure_file(FS_Service.ini ${CMAKE_CURRENT_BINARY_DIR}/FS_Service.ini COPYONLY)

