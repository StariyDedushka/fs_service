# Абсолютные пути
set(SPDLOG_ROOT ${CMAKE_SOURCE_DIR}/include/spdlog)
set(SPDLOG_LIB_PATH ${SPDLOG_ROOT}/build/libspdlog.a)
set(SPDLOG_INCLUDE_DIR ${SPDLOG_ROOT}/include)  # ← Путь к include папке

# Отладочная информация
message(STATUS "SPDLOG_ROOT: ${SPDLOG_ROOT}")
message(STATUS "SPDLOG_LIB_PATH: ${SPDLOG_LIB_PATH}")
message(STATUS "SPDLOG_INCLUDE_DIR: ${SPDLOG_INCLUDE_DIR}")

# Проверяем существование
if(NOT EXISTS ${SPDLOG_LIB_PATH})
    message(WARNING "spdlog library not found at: ${SPDLOG_LIB_PATH}")
else()
    message(STATUS "Found spdlog library")
endif()

if(NOT EXISTS ${SPDLOG_INCLUDE_DIR})
    message(FATAL_ERROR "spdlog headers not found at: ${SPDLOG_INCLUDE_DIR}")
else()
    # Проверяем наличие spdlog.h
    if(EXISTS ${SPDLOG_INCLUDE_DIR}/spdlog/spdlog.h)
        message(STATUS "Found spdlog/spdlog.h")
    else()
        message(FATAL_ERROR "spdlog/spdlog.h not found in ${SPDLOG_INCLUDE_DIR}")
    endif()
endif()

# Создаем импортируемую цель
add_library(spdlog_static STATIC IMPORTED GLOBAL)

set_target_properties(spdlog_static PROPERTIES
    IMPORTED_LOCATION ${SPDLOG_LIB_PATH}
    INTERFACE_INCLUDE_DIRECTORIES ${SPDLOG_INCLUDE_DIR}
)

# Утилитарная библиотека
set(utility_sources
    applicationconfiguration.cpp
    applicationconfiguration.h
    deviceinfostorage.cpp
    deviceinfostorage.h
    ini.h
    globaldefines.h
    logging.cpp
    logging.h
)

add_library(utility_lib STATIC ${utility_sources})

# Ключевой момент: добавляем путь к заголовкам
target_include_directories(utility_lib
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SPDLOG_INCLUDE_DIR}  # ← Должно добавить include/spdlog/include
)

target_link_libraries(utility_lib
    PRIVATE
    Qt6::Core
    spdlog_static
)

# Для Windows/Mingw
if(MINGW OR WIN32)
    target_link_libraries(utility_lib PRIVATE ws2_32)
endif()
