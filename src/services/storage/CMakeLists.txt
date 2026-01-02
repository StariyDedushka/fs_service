add_library(storage STATIC
    deviceinfostorage.cpp
    deviceinfostorage.h
)

target_include_directories(storage
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    # Где главный проект будет искать заголовки библиотеки
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    # Где внешние проекты будут искать заголовки этой библиотеки
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(storage
    PRIVATE
    Qt6::Core
    PRIVATE
    utils
)
