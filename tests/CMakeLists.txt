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
