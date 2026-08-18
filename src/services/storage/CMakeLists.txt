add_library(storage STATIC
    logrepository.h
    logrepository.cpp
    reportmetadata.h
    logprocessor.cpp
    logprocessor.h
    # sdreader.cpp
    # sdreader.h
)

target_include_directories(storage
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(storage
    PRIVATE
        Qt6::Core
        Qt6::Qml
        Qt6::Sql
        utils
)
