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

find_package(Qt6 6.10 REQUIRED COMPONENTS Quick Core PrintSupport Sql SerialPort)

qt_standard_project_setup()

add_subdirectory(src/reports)
add_subdirectory(src/UI)
add_subdirectory(src/utility)
add_subdirectory(src/serial)

# Создаем исполняемый файл
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/dialog.cpp
    src/dialog.h
    src/users.cpp
    src/users.h
    src/applicationcontext.cpp
    src/applicationcontext.h
    src/UI/ui.qrc
    src/UI/icons.qrc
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
    reports_lib
    utility_lib
    serial_lib
    ui_lib
    Qt6::Core
)

source_group("Header Files" FILES
    src/mainwindow.h
    src/dialog.h
    src/users.h
    src/applicationcontext.h
)

source_group("Source Files" FILES
    src/main.cpp
    src/mainwindow.cpp
    src/dialog.cpp
    src/users.cpp
    src/applicationcontext.cpp
)

source_group("QML files" FILES
    src/UI/*.qml
)

# Для отладки: выводим информацию о путях
message(STATUS "Binary dir: ${CMAKE_CURRENT_BINARY_DIR}")
message(STATUS "Source dir: ${CMAKE_CURRENT_SOURCE_DIR}")

# Группировка файлов в IDE
# source_group("Header Files" FILES ${HEADER_FILES})
# source_group("Source Files" FILES ${SOURCE_FILES})
# source_group("QML Files" FILES ${QML_FILES})

# Копирование INI файла
configure_file(FS_Service.ini ${CMAKE_CURRENT_BINARY_DIR}/FS_Service.ini COPYONLY)

# Копирование ресурсов
file(COPY resources DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# Устанавливаем каталоги для Qt Creator
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_GLOBAL_SOURCE_DIRS
    "src"
    "include"
)
