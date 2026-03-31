add_library(reports STATIC
    exporttable.cpp
    exporttable.h
    journal.cpp
    journal.h
    databridge.h
    databridge.cpp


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
