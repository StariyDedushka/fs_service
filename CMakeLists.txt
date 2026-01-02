cmake_minimum_required(VERSION 3.16)

project(fs_service VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(QT_PATH "/opt/Qt/6.10.1/gcc_64")
set(CMAKE_PREFIX_PATH ${QT_PATH})

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/include/spdlog/build)

find_package(spdlog
    NAMES spdlog
    PATHS ${CMAKE_SOURCE_DIR}/include/spdlog/build
    NO_DEFAULT_PATH
)

find_package(Qt6 6.10 REQUIRED COMPONENTS Quick Core PrintSupport Sql SerialPort Gui)

qt_standard_project_setup()

add_subdirectory(src/utils)
add_subdirectory(src/core)
add_subdirectory(src/services)
add_subdirectory(src/services/serial)
add_subdirectory(src/services/reports)
add_subdirectory(src/services/storage)
add_subdirectory(src/ui)


# Создаем исполняемый файл
add_executable(${PROJECT_NAME}
    src/core/main.cpp
    src/ui/ui.qrc
    src/ui/icons.qrc
)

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
    # utility
    ui
)

# Из-за проблем с путями в Qt6 нужно явно указать эти пути для некоторых модулей
target_include_directories(${PROJECT_NAME} PRIVATE
    ${Qt6Core_INCLUDE_DIRS}
    ${Qt6Gui_INCLUDE_DIRS}
    ${Qt6PrintSupport_INCLUDE_DIRS}
    ${Qt6SerialPort_INCLUDE_DIRS}
)


# source_group("QML files" FILES
#     src/ui/*.qml
# )

# Для отладки: выводим информацию о путях
message(STATUS "Binary dir: ${CMAKE_CURRENT_BINARY_DIR}")
message(STATUS "Source dir: ${CMAKE_CURRENT_SOURCE_DIR}")


# Копирование INI файла
configure_file(FS_Service.ini ${CMAKE_CURRENT_BINARY_DIR}/FS_Service.ini COPYONLY)

