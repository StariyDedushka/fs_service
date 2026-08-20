add_library(reports STATIC
    abstractpdfexporter.h
    abstractpdfexporter.cpp
    chartexportbridge.h
    chartexportbridge.cpp
    pdfexportersi3k.cpp
    pdfexportersi3k.h
    pdfexporter102.cpp
    pdfexporter102.h
    pdfexporter212.cpp
    pdfexporter212.h


    databridge.h
    databridge.cpp
    abstractexporttable.h
    exporttable102.cpp
    exporttable102.h
    exporttable212.cpp
    exporttable212.h
    exporttablesi3k.cpp
    exporttablesi3k.h


    exportersignalproxy.h
    iexportdataprovider.h
    exportmanager.h exportmanager.cpp
    exportdataaggregator.h exportdataaggregator.cpp
)

# === Путь к собранной статической библиотеке QXlsx ===
set(QXLSX_ROOT "/home/leonidas/programming/qt_projects/fs_service/include/QXlsx-1.5.0/install")

# Автоматический выбор Debug/Release
if(CMAKE_BUILD_TYPE MATCHES Debug)
    set(QXLSX_LIB_DIR "${QXLSX_ROOT}/debug/lib")
    set(QXLSX_INCLUDE_DIR "${QXLSX_ROOT}/debug/include")
else()
    set(QXLSX_LIB_DIR "${QXLSX_ROOT}/release/lib")
    set(QXLSX_INCLUDE_DIR "${QXLSX_ROOT}/release/include")
endif()

# Если Debug версия не существует, используем Release
if(NOT EXISTS "${QXLSX_LIB_DIR}/libQXlsx.a")
    set(QXLSX_LIB_DIR "${QXLSX_ROOT}/release/lib")
    set(QXLSX_INCLUDE_DIR "${QXLSX_ROOT}/release/include")
endif()

# === Подключение заголовочных файлов ===
# ВАЖНО: QXlsx include сделан PUBLIC, чтобы core тоже видел эти заголовки
target_include_directories(reports
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${QXLSX_INCLUDE_DIR}           # ← ПУБЛИЧНЫЙ доступ к заголовкам QXlsx
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# === Линковка библиотек ===
target_link_libraries(reports
    PUBLIC
    Qt6::PrintSupport
    Qt6::Gui
    ${QXLSX_LIB_DIR}/libQXlsx.a    # ← ПУБЛИЧНЫЙ линк, чтобы core тоже знал о QXlsx
    PRIVATE
    utils
    storage
    serial
)