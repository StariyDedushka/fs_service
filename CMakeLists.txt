cmake_minimum_required(VERSION 3.16)

project(fs_service VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Lowered from 6.11 to 6.10: nothing in this codebase actually needs a 6.11-only
# API — verified empirically by building the entire project (every .cpp and every
# .qml file) against Qt 6.10.3 with zero errors. 6.11 was just whatever happened to
# be installed on the machine this project was originally developed on, not a real
# requirement — keeping it pinned to 6.11 needlessly blocked building against Qt
# 6.10.x installs (e.g. Fedora's own qt6-* packages, or any Windows machine that
# hasn't/can't install 6.11 specifically).
find_package(Qt6 6.10 REQUIRED COMPONENTS Quick QuickControls2 Qml Core PrintSupport SerialPort Gui WebEngineQuick Multimedia WebChannel Sql GuiPrivate)

qt_standard_project_setup(REQUIRES 6.10)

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

FetchContent_Declare(
  spdlog
  GIT_REPOSITORY https://github.com/gabime/spdlog.git
  GIT_TAG        v1.15.0
)

FetchContent_MakeAvailable(spdlog)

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

# Отключаем сборку примеров и тестов, если они есть, чтобы ускорить сборку
set(QXLSX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QXLSX_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(QXlsx)

add_subdirectory(src/utils)
add_subdirectory(src/core)
add_subdirectory(src/services)
add_subdirectory(src/services/serial)
add_subdirectory(src/services/reports)
add_subdirectory(src/services/storage)
add_subdirectory(src/ui)

# fs_service_daemon is a separate project that lives in a sibling directory
# (../fs_service_daemon), not nested inside this repo — add_subdirectory() needs an
# explicit BINARY_DIR whenever SOURCE_DIR sits outside the current source tree,
# otherwise CMake tries to map its build files onto a path outside this project's
# binary tree and fails. Building it here (rather than requiring a separate build)
# is what makes `cmake --build .` produce both fs_service.exe/appfs_service_daemon.exe
# from one configure/build pass. Warns and skips (doesn't hard-fail) when the sibling
# checkout isn't present, so fs_service alone still configures on its own.
set(FS_SERVICE_DAEMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../fs_service_daemon")
if(EXISTS "${FS_SERVICE_DAEMON_DIR}/CMakeLists.txt")
    add_subdirectory(${FS_SERVICE_DAEMON_DIR} ${CMAKE_CURRENT_BINARY_DIR}/fs_service_daemon)
else()
    message(WARNING "fs_service_daemon not found at ${FS_SERVICE_DAEMON_DIR} -- appfs_service_daemon will not be built. Place it as a sibling directory of fs_service to include it.")
endif()

# Создаем исполняемый файл
qt_add_executable(${PROJECT_NAME}
    src/core/main.cpp
)

# -fuse-ld=mold and -pipe are GCC/Clang-only flags — unconditionally passing them
# breaks an MSVC build (cl.exe/link.exe don't understand either), so both are gated
# behind NOT MSVC rather than NOT WIN32: a MinGW-w64 toolchain on Windows still
# understands them fine, only MSVC needs to be excluded.
if(NOT MSVC)
    target_link_options(${PROJECT_NAME} PRIVATE "LINKER:-fuse-ld=mold")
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

