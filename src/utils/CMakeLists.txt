add_library(utils
    logging.cpp
    logging.h
    data_structures.h
)

target_include_directories(utils
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# spdlog::spdlog comes from the root CMakeLists.txt's FetchContent_MakeAvailable(spdlog)
# — built fresh from source at configure time, so this works on any machine/fresh
# checkout. This used to instead be a hand-built IMPORTED target pointing at a
# hardcoded include/spdlog/build/libspdlog.a path that nothing in this project's own
# build process ever produced — it only ever "worked" on machines where someone had
# manually pre-built spdlog at that exact path outside of git history. On any fresh
# checkout (confirmed: a from-scratch build against Qt 6.10.3 in an isolated test)
# the final link step failed with "no rule to make target .../libspdlog.a" — this is
# the most likely cause of any from-scratch Windows/Linux build silently failing.
target_link_libraries(utils
    PUBLIC
    Qt6::Core
    Qt::Qml
    spdlog::spdlog
)

if(MINGW OR WIN32)
    target_link_libraries(utils PRIVATE ws2_32)
endif()
