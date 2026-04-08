add_library(reports STATIC
<<<<<<< HEAD
    exporttable.cpp
    exporttable.h
=======
>>>>>>> dev1
    journal.cpp
    journal.h
    databridge.h
    databridge.cpp
<<<<<<< HEAD


)
=======
    abstractexporttable.h
    exporttable1xx.cpp
    exporttable1xx.h
    exporttable2xx.cpp
    exporttable2xx.h
    exporttablesi3k.cpp
    exporttablesi3k.h
    exportdispatcher.cpp
    exportdispatcher.h
>>>>>>> dev1

    exportersignalproxy.h
)
add_subdirectory(${CMAKE_SOURCE_DIR}/include/QXlsx-1.5.0/QXlsx
                 ${CMAKE_BINARY_DIR}/QXlsx)
target_include_directories(reports
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    # Где главный проект будет искать заголовки библиотеки
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    # Где внешние проекты будут искать заголовки этой библиотеки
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
