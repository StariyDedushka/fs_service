set(utility_sources
    applicationconfiguration.cpp
    applicationconfiguration.h
    deviceinfostorage.cpp
    deviceinfostorage.h
    logging.cpp
    logging.h
)


add_library(utility_lib STATIC ${utility_sources})

target_include_directories(utility_lib
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(utility_lib
    PRIVATE
    Qt6::Core
    spdlog::spdlog $<$<BOOL:${MINGW}>:ws2_32>
)
