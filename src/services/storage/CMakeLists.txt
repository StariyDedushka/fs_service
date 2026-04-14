add_library(storage STATIC
    # 1xxstorage.cpp
    # 1xxstorage.h
    # si3kstorage.cpp
    # si3kstorage.h
    # abstractinfostorage.h
    # deviceinfodispatcher.cpp
    # deviceinfodispatcher.h
    unifiedinfostorage.h
    unifiedinfostorage.cpp
    abstractlogprocessor.h
    logprocessor1xx.cpp
    logprocessor1xx.h
    logprocessorsi3k.cpp
    logprocessorsi3k.h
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
