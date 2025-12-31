add_library(serial_lib STATIC
    serialportmanager.cpp
    serialportmanager.h
    exportdatafrombytes.cpp
    exportdatafrombytes.h
)

target_include_directories(serial_lib
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(serial_lib
    PRIVATE
    Qt6::Core
    Qt6::SerialPort
    utility_lib
)
