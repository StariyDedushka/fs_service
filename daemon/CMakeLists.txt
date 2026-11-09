# fs_service_daemon -- the companion program that watches COM ports and launches
# fs_service when a device appears. It lives in this repo (daemon/) and is built as a
# subdirectory of the main project: it links the GUI's `utils` target and is shipped
# in the same installer/RPM under the same release tag as the GUI, so it has no
# standalone build of its own (see docs/claude/architecture.md and logging.md).
cmake_minimum_required(VERSION 3.16)

# Version comes from the repo-root VERSION file through the parent project's
# FS_SERVICE_VERSION variable -- one version for one release, so a daemon log line
# can never report a version that doesn't match the GUI it ships with. The daemon's
# executable filename stays unversioned (it is an internal component, see
# docs/claude/versioning.md).
project(fs_service_daemon VERSION ${FS_SERVICE_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core SerialPort Gui)

qt_standard_project_setup(REQUIRES 6.10)

# Second RPATH entry (alongside $ORIGIN/../lib below) pointing at the actual Qt lib
# dir used for this build -- makes running the just-built binary directly (Qt
# Creator's Run button, `./appfs_service_daemon` from the build dir) resolve
# against the correct Qt install without LD_LIBRARY_PATH set manually, since
# $ORIGIN/../lib only exists in the installed layout. Purely additive.
get_filename_component(FS_SERVICE_DAEMON_QT_LIB_DIR "${Qt6_DIR}/../.." ABSOLUTE)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
    @ONLY
)

qt_add_executable(appfs_service_daemon
    src/core/main.cpp
    src/serial/serialmanager.cpp
    src/serial/serialmanager.h
    src/serial/serialprotocoldispatcher.cpp
    src/serial/serialprotocoldispatcher.h

    src/serial/abstractserialprotocol.h
    src/serial/protocolsi3k.cpp
    src/serial/protocolsi3k.h
    src/serial/protocol102.cpp
    src/serial/protocol102.h
    src/serial/protocol212.cpp
    src/serial/protocol212.h
    src/core/applicationinterface.h src/core/applicationinterface.cpp
)

target_include_directories(appfs_service_daemon PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appfs_service_daemon PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appfs_service_daemon
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
    # The daemon is normally launched only via deploy/linux/fs-service-daemon-wrapper.sh,
    # which sets LD_LIBRARY_PATH to the bundled Qt libs -- without this, the raw binary's
    # RUNPATH is whatever the build machine's own Qt install happened to be, meaningless
    # on any other machine, and launching it any other way (a systemd unit, a Windows
    # Run-key/Startup entry, direct invocation) fails with "QtCore/QtSerialPort missing".
    # BUILD_WITH_INSTALL_RPATH applies this to the build-tree binary directly, so
    # deploy/linux/fs-service.spec's existing raw `install -Dm755` copy (not
    # `cmake --install`) still picks up a binary that already carries the right RPATH.
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "$ORIGIN/../lib;${FS_SERVICE_DAEMON_QT_LIB_DIR}"
)

target_link_libraries(appfs_service_daemon
    PRIVATE
    Qt6::Core
    Qt6::SerialPort
    Qt6::Gui
    # Reuses the GUI's Logger as-is (../src/utils, no GUI/QML dependency of its own)
    # instead of a second logger implementation -- that target is defined by the
    # parent CMakeLists.txt, which is why this daemon is built as its subdirectory and
    # why it has no standalone build. See docs/claude/logging.md.
    utils
)

install(TARGETS appfs_service_daemon
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
