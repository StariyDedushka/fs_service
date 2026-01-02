add_library(services STATIC)

target_include_directories(services
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(services
    PRIVATE
    serial
    storage
    reports
)
