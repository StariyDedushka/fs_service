add_library(reports_lib STATIC
    exportcsv.cpp
    exportcsv.h
    graphics.cpp
    graphics.h
    journal.cpp
    journal.h
)

target_include_directories(reports_lib
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(reports_lib
    PRIVATE
    Qt6::Core
    Qt6::Widgets
    utility_lib
    serial_lib
)
