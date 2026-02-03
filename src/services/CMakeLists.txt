add_library(services INTERFACE)

# target_include_directories(services
#     PUBLIC
#     ${CMAKE_CURRENT_SOURCE_DIR}
# )

target_link_libraries(services
    INTERFACE
    serial
    storage
    reports
)
