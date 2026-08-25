add_library(core STATIC
    # Application
    application/applicationcontext.cpp
    application/applicationcontext.h
    # application/daemoncore.cpp
    # application/daemoncore.h
    application/settings.cpp
    application/settings.h
    application/autostartmanager.cpp
    application/autostartmanager.h

    # ViewModels
    viewmodels/tablemodelintervals.cpp
    viewmodels/tablemodelintervals.h
    viewmodels/tablemodelviolations.cpp
    viewmodels/tablemodelviolations.h

    viewmodels/presets.h

    main.cpp
    application/ini.h
    application/isettings.h
)


target_include_directories(core
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    # Где главный проект будет искать заголовки библиотеки
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    # Где внешние проекты будут искать заголовки этой библиотеки
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    # Generated version.h (see root CMakeLists.txt's configure_file() call) -- main.cpp
    # is compiled both here (into core.a) and directly into the fs_service executable
    # target, so this needs to be PUBLIC to reach both.
    ${CMAKE_BINARY_DIR}/generated
)


target_link_libraries(core
    PUBLIC
    Qt6::Core
    Qt6::Qml
    PRIVATE
    Qt6::QuickControls2
    services
    utils
)

# Для Windows/Mingw
if(MINGW OR WIN32)
    target_link_libraries(core PRIVATE ws2_32)
endif()








