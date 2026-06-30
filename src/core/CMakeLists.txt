add_library(core STATIC
    # Application
    application/applicationcontext.cpp
    application/applicationcontext.h
    # application/applicationconfiguration.cpp
    # application/applicationconfiguration.h
    application/daemoncore.cpp
    application/daemoncore.h

    # ViewModels
    viewmodels/viewmodelbase.cpp
    viewmodels/viewmodelbase.h
    viewmodels/tablemodelintervals.cpp
    viewmodels/tablemodelintervals.h
    viewmodels/tablemodelviolations.cpp
    viewmodels/tablemodelviolations.h

    viewmodels/presets.h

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
    Qt6::Qml
    PRIVATE
    services
    utils
)

# Для Windows/Mingw
if(MINGW OR WIN32)
    target_link_libraries(core PRIVATE ws2_32)
endif()








