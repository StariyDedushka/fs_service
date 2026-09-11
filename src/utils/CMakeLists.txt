# Always STATIC, not left to follow the ambient BUILD_SHARED_LIBS default: this is a
# small, internal-only helper (logging + shared data structs) linked into both
# fs_service and appfs_service_daemon from the same build, never meant to be loaded
# as a standalone shared library. Locally BUILD_SHARED_LIBS is unset (defaults to
# static already), but Fedora's RPM %cmake macro explicitly passes
# -DBUILD_SHARED_LIBS:BOOL=ON, which silently turned this into libutils.so -- a real
# runtime dependency deploy/linux/fs-service.spec's %install never actually copied
# into the package (its ldd-based bundling loop only looks under the Qt prefix), so
# the packaged app would have crashed on launch with "libutils.so: cannot open
# shared object file" even after fixing the RPM's unresolvable Requires: on it.
# Confirmed via a real `rpmbuild`/`rpm -qp --requires` pass, not just a successful
# local build.
add_library(utils STATIC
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
