cmake_minimum_required(VERSION 3.16)

project(fs_service VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/include/spdlog/build)

find_package(Qt6 6.11 REQUIRED COMPONENTS Quick Qml Core PrintSupport SerialPort Gui WebEngineQuick Multimedia WebChannel Sql GuiPrivate)

qt_standard_project_setup(REQUIRES 6.11)
add_subdirectory(src/utils)
add_subdirectory(src/core)
add_subdirectory(src/services)
add_subdirectory(src/services/serial)
add_subdirectory(src/services/reports)
add_subdirectory(src/services/storage)
add_subdirectory(src/ui)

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
)

# Отключаем сборку примеров и тестов, если они есть, чтобы ускорить сборку
set(QXLSX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QXLSX_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(QXlsx)


# Создаем исполняемый файл
qt_add_executable(${PROJECT_NAME}
    src/core/main.cpp
)

target_link_options(${PROJECT_NAME} PRIVATE "LINKER:-fuse-ld=mold")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pipe")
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

