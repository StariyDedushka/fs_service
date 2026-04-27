add_library(utils
    logging.cpp
    logging.h
    globaldefines.h
    data_structures.h
)

# Абсолютные пути
set(SPDLOG_ROOT ${CMAKE_SOURCE_DIR}/include/spdlog)
set(SPDLOG_LIB_PATH ${SPDLOG_ROOT}/build/libspdlog.a)
set(SPDLOG_INCLUDE_DIR ${SPDLOG_ROOT}/include)  # ← Путь к include папке

# Отладочная информация
message(STATUS "SPDLOG_ROOT: ${SPDLOG_ROOT}")
message(STATUS "SPDLOG_LIB_PATH: ${SPDLOG_LIB_PATH}")
message(STATUS "SPDLOG_INCLUDE_DIR: ${SPDLOG_INCLUDE_DIR}")


# Создаем импортируемую цель
add_library(spdlog_static STATIC IMPORTED GLOBAL)

set_target_properties(spdlog_static PROPERTIES
    IMPORTED_LOCATION ${SPDLOG_LIB_PATH}
    INTERFACE_INCLUDE_DIRECTORIES ${SPDLOG_INCLUDE_DIR}
)

target_include_directories(utils
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SPDLOG_INCLUDE_DIR}
)

target_link_libraries(utils
    PUBLIC
    Qt6::Core
    Qt::Qml
    spdlog_static
)

if(MINGW OR WIN32)
    target_link_libraries(utils PRIVATE ws2_32)
endif()

