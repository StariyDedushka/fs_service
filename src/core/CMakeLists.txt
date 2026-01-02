add_library(core STATIC
    applicationcontext.cpp
    applicationcontext.h
    applicationconfiguration.cpp
    applicationconfiguration.h
    main.cpp
    ini.h
)



target_include_directories(core
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    # Где главный проект будет искать заголовки библиотеки
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    # Где внешние проекты будут искать заголовки этой библиотеки
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(core
    PUBLIC
    Qt6::Core
    serial
    reports
    storage
    utils
)

# Для Windows/Mingw
if(MINGW OR WIN32)
    target_link_libraries(utility PRIVATE ws2_32)
endif()








