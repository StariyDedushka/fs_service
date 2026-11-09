add_library(serial STATIC
    abstractserialprotocol.h
    devicestatus.cpp
    devicestatus.h
    serialconnectionmanager.cpp
    serialconnectionmanager.h
    serialprotocoldispatcher.cpp
    serialprotocoldispatcher.h
    protocol102.cpp
    protocol102.h
    protocolsi3k.cpp
    protocolsi3k.h
    protocol212.cpp
    protocol212.h
    serialmanager.cpp
    serialmanager.h
    serialtransport.cpp
    serialtransport.h
    si3ktablehandler.cpp
    si3ktablehandler.h
    si3ktablegateway.cpp
    si3ktablegateway.h
    sdlogextractor.cpp
    sdlogextractor.h
    sdblockheader.cpp
    sdblockheader.h
    sdtimestampresolver.cpp
    sdtimestampresolver.h
    sdreaderworker.cpp
    sdreaderworker.h
    sdmanager.cpp
    sdmanager.h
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
