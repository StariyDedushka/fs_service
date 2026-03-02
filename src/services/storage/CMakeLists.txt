add_library(storage STATIC
    1xxstorage.cpp
    1xxstorage.h
    si3kstorage.cpp
    si3kstorage.h
    iinfostorage.h
    deviceinfofactory.cpp
    deviceinfofactory.h
    databasemanager.cpp
    databasemanager.h
)

# qt_add_qml_module(storage
#     URI fs_service.Storage
#     VERSION 1.0
#     STATIC
#     OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/fs_service/Storage
#     SOURCES
#         deviceinfostorage.cpp
#         deviceinfostorage.h
# )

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
