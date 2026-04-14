add_library(serial STATIC
    # serial1xxmanager.cpp
    # serial1xxmanager.h
    # serialsi3kmanager.cpp
    # serialsi3kmanager.h



    # serialsignalproxy.h

    # abstractserialmanager.h
    abstractserialprotocol.h
    serialmanagerdispatcher.cpp
    serialmanagerdispatcher.h
    protocol1xx.cpp
    protocol1xx.h
    protocolsi3k.cpp
    protocolsi3k.h
    serialmanager.cpp
    serialmanager.h

    # exportdatafrombytes.cpp
    # exportdatafrombytes.h
)


target_include_directories(serial
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    # Где главный проект будет искать заголовки библиотеки
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    # Где внешние проекты будут искать заголовки этой библиотеки
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(serial
    PUBLIC
    Qt6::SerialPort
    PRIVATE
    storage
    utils
)
