find_package(Qt6 REQUIRED COMPONENTS Test)

qt_add_executable(test_protocol102_eeprom
    serial/test_protocol102_eeprom.cpp
)

target_link_libraries(test_protocol102_eeprom
    PRIVATE
    Qt6::Test
    serial
    # serial links these PRIVATE itself, so its PUBLIC include dirs (data_structures.h
    # etc.) don't propagate transitively -- needed directly here too.
    utils
    storage
)

add_test(NAME test_protocol102_eeprom COMMAND test_protocol102_eeprom)

# Control-range write encoding: 212 per-sensor EEPROM offsets + disabled sentinel,
# 102 temperature/humidity flags. Regression for R7/R8/R11, testable without hardware.
qt_add_executable(test_control_range_writes
    serial/test_control_range_writes.cpp
)

target_link_libraries(test_control_range_writes
    PRIVATE
    Qt6::Test
    serial
    utils
)

add_test(NAME test_control_range_writes COMMAND test_control_range_writes)

# SI-3K log framing: 0x3B inside the binary payload must not truncate the log, and
# timestamps must advance by the record's `amount`.
qt_add_executable(test_si3k_log_parse
    serial/test_si3k_log_parse.cpp
)

target_link_libraries(test_si3k_log_parse
    PRIVATE
    Qt6::Test
    serial
    storage
    reports
    utils
)

target_compile_definitions(test_si3k_log_parse
    PRIVATE FS_SERVICE_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)

add_test(NAME test_si3k_log_parse COMMAND test_si3k_log_parse)
set_tests_properties(test_si3k_log_parse PROPERTIES LABELS "realdata")

# SI-3K verdict policy: the device's dynamic tolerance table decides, not any raw
# excursion; and an unread table must not produce a НОРМА/НАРУШЕНИЕ verdict.
qt_add_executable(test_violation_table
    core/test_violation_table.cpp
    ${CMAKE_SOURCE_DIR}/src/core/viewmodels/tablemodelintervals.cpp
    ${CMAKE_SOURCE_DIR}/src/core/viewmodels/tablemodelviolations.cpp
)

target_include_directories(test_violation_table
    PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core/viewmodels
    ${CMAKE_SOURCE_DIR}/src/utils
    ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(test_violation_table
    PRIVATE
    Qt6::Test
    Qt6::Core
    utils
)

add_test(NAME test_violation_table COMMAND test_violation_table)

# SD block headers: device identity (model/serial/date) + per-device splitting, plus an
# optional real-card check when FS_SERVICE_SD_TEST_FILE points at a TH_Data.bin.
qt_add_executable(test_sd_block_headers
    serial/test_sd_block_headers.cpp
)

target_link_libraries(test_sd_block_headers
    PRIVATE
    Qt6::Test
    serial
    storage
    reports
    utils
)

add_test(NAME test_sd_block_headers COMMAND test_sd_block_headers)
target_compile_definitions(test_sd_block_headers
    PRIVATE FS_SERVICE_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
set_tests_properties(test_sd_block_headers PROPERTIES LABELS "realdata")

qt_add_executable(test_log_timestamp_types
    storage/test_log_timestamp_types.cpp
)

target_link_libraries(test_log_timestamp_types
    PRIVATE
    Qt6::Test
    storage
    utils
)

add_test(NAME test_log_timestamp_types COMMAND test_log_timestamp_types)

# Decompression must keep the first measurement and its timestamp (it used to drop
# point 0 and shift every value one interval earlier), plus humidity-aware statistics.
qt_add_executable(test_log_decompression
    storage/test_log_decompression.cpp
)

target_link_libraries(test_log_decompression
    PRIVATE
    Qt6::Test
    storage
    utils
)

add_test(NAME test_log_decompression COMMAND test_log_decompression)

# Twice-daily journal rule (customer complaint R4/R10/R12) -- pure aggregation,
# taken from the reference tool's Journal::calculateRangeOfEachDay().
qt_add_executable(test_journal_aggregator
    reports/test_journal_aggregator.cpp
)

target_link_libraries(test_journal_aggregator
    PRIVATE
    Qt6::Test
    reports
    # reports links utils PRIVATE, so its public include dir (data_structures.h)
    # doesn't propagate to this consumer.
    utils
)

add_test(NAME test_journal_aggregator COMMAND test_journal_aggregator)

# End-to-end xlsx generation with a fake provider: 102 humidity column (R3), 212
# disabled-range dashes (R13), 212 sensor suffix in file names (R14).
qt_add_executable(test_report_tables
    reports/test_report_tables.cpp
)

target_link_libraries(test_report_tables
    PRIVATE
    Qt6::Test
    reports
    utils
)

add_test(NAME test_report_tables COMMAND test_report_tables)
