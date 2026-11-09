add_library(reports STATIC
    abstractpdfexporter.h
    abstractpdfexporter.cpp
    # Journal row aggregation kept in its own pure module (unit-tested).
    journalaggregator.h
    journalaggregator.cpp
    # Report file naming kept in its own pure module (unit-tested).
    reportnaming.h
    reportnaming.cpp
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

# QXlsx::QXlsx comes from the root CMakeLists.txt's FetchContent_MakeAvailable(QXlsx)
# — built fresh from source at configure time, so this works on any machine/fresh
# checkout. This used to instead be a hardcoded absolute path
# ("/home/leonidas/programming/qt_projects/fs_service/include/QXlsx-1.5.0/install/...")
# to a manually pre-built libQXlsx.a — broken on any machine other than the one that
# exact path was typed for (not just "a fresh checkout somewhere else", literally
# any other username/directory layout), and even there it was a Linux ELF static
# library, so it could never have worked for a Windows build regardless of path.
# Its own CMakeLists.txt exports public include dirs via the target already, so no
# separate QXLSX_INCLUDE_DIR is needed here (same pattern as spdlog::spdlog in
# src/utils/CMakeLists.txt — see that file's comment for the fuller story).
target_include_directories(reports
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(reports
    PUBLIC
    Qt6::PrintSupport
    Qt6::Gui
    QXlsx::QXlsx
    PRIVATE
    utils
    storage
    serial
)