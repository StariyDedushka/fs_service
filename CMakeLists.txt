cmake_minimum_required(VERSION 3.16)

project(fs_service VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(QT_PATH "/opt/Qt/6.10.1/gcc_64")
set(CMAKE_PREFIX_PATH ${QT_PATH})

find_package(Qt6 6.10 REQUIRED COMPONENTS Quick Core PrintSupport Sql SerialPort)

qt_standard_project_setup()

# Получаем все исходные файлы
file(GLOB_RECURSE SOURCE_FILES "source/*.cpp")
file(GLOB_RECURSE HEADER_FILES "include/*.h")
set(RSC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/rsc")

# Получаем ВСЕ QML файлы
file(GLOB_RECURSE QML_FILES
    "qml/*.qml"
    "qml/*.js"
    "qml/*.qmlc"
)


file(GLOB_RECURSE IMG_FILES
    "${RSC_DIR}/*.png"
    "${RSC_DIR}/*.jpg"
    "${RSC_DIR}/*.ico"
)

message(STATUS "Found image files: ${IMG_FILES}")

# Создаем QRC файл динамически со всеми QML файлами
set(QRC_CONTENT "<RCC>\n  <qresource prefix=\"/\">\n")

foreach(QML_FILE ${QML_FILES})
    # Получаем относительный путь от корня проекта
    file(RELATIVE_PATH RELATIVE_QML_FILE ${CMAKE_CURRENT_SOURCE_DIR} ${QML_FILE})
    string(APPEND QRC_CONTENT "    <file alias=\"${RELATIVE_QML_FILE}\">${QML_FILE}</file>\n")
endforeach()

string(APPEND QRC_CONTENT "  </qresource>\n")



if(IMG_FILES)
    set(QRC_CONTENT "${QRC_CONTENT}  <qresource prefix=\"/rsc\">\n")

    foreach(IMG_FILE ${IMG_FILES})
	get_filename_component(FILENAME ${IMG_FILE} NAME)
	file(RELATIVE_PATH RELATIVE_IMG_FILE ${CMAKE_CURRENT_SOURCE_DIR} ${IMG_FILE})
	set(QRC_CONTENT "${QRC_CONTENT}    <file alias=\"${FILENAME}\">${IMG_FILE}</file>\n")
    endforeach()

    set(QRC_CONTENT "${QRC_CONTENT}  </qresource>\n")
endif()

set(QRC_CONTENT "${QRC_CONTENT}</RCC>")

# Записываем QRC файл
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/qml_resources.qrc" ${QRC_CONTENT})

message(STATUS "Found QML files: ${QML_FILES}")
message(STATUS "QRC file created at: ${CMAKE_CURRENT_BINARY_DIR}/qml_resources.qrc")

# Создаем исполняемый файл
qt_add_executable(appfs_service
    ${SOURCE_FILES}
    ${HEADER_FILES}
    ${CMAKE_CURRENT_BINARY_DIR}/qml_resources.qrc
)

# Это поможет Qt Creator найти QML файлы
set_property(TARGET appfs_service PROPERTY QT_QML_SOURCES "${QML_FILES}")
set_property(TARGET appfs_service PROPERTY QT_QML_MODULES "${CMAKE_CURRENT_SOURCE_DIR}/qml")

target_include_directories(appfs_service PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(appfs_service PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/spdlog)

# Устанавливаем свойства для правильной работы в Qt Creator
set_target_properties(appfs_service PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
    AUTOGEN_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR}/fs_service_autogen
)

target_link_libraries(appfs_service
    PRIVATE Qt6::Quick
    Qt6::Core
    Qt6::PrintSupport
    Qt6::Sql
    Qt6::SerialPort
)

# Для отладки: выводим информацию о путях
message(STATUS "Binary dir: ${CMAKE_CURRENT_BINARY_DIR}")
message(STATUS "Source dir: ${CMAKE_CURRENT_SOURCE_DIR}")
message(STATUS "QML files will be embedded in: ${CMAKE_CURRENT_BINARY_DIR}/qml_resources.qrc")

# Группировка файлов в IDE
source_group("Header Files" FILES ${HEADER_FILES})
source_group("Source Files" FILES ${SOURCE_FILES})
source_group("QML Files" FILES ${QML_FILES})
source_group("Resources" FILES ${CMAKE_CURRENT_BINARY_DIR}/qml_resources.qrc)


# Копируем QML файлы в директорию сборки для отладки
# Эта команда позволит Qt Creator видеть QML файлы в build директории
# add_custom_command(TARGET appfs_service POST_BUILD
#     COMMAND ${CMAKE_COMMAND} -E make_directory
#         $<TARGET_FILE_DIR:appfs_service>/qml
#     COMMAND ${CMAKE_COMMAND} -E copy_directory
#         ${CMAKE_CURRENT_SOURCE_DIR}/qml
# 	$<TARGET_FILE_DIR:appfs_service>/qml
#     COMMENT "Copying QML files to build directory"
# )


# Устанавливаем каталоги для Qt Creator
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_GLOBAL_SOURCE_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/source"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/qml"
)

# Указываем, что это приложение с QML
set_target_properties(appfs_service PROPERTIES
    QT_QML_IMPORT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/qml"
    QT_QML_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml"
)
