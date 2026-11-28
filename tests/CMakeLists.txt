# Headless tests, not part of the default build:
#   cmake -B build -DANYTONE_BUILD_TESTS=ON && cmake --build build --target list-order-test
#   build/tests/list-order-test <codeplug.atd> [...]
find_package(Qt6 REQUIRED COMPONENTS Core SerialPort Network)

qt_add_executable(list-order-test
    list_order_test.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/device.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/device.h
)
set_target_properties(list-order-test PROPERTIES
    CXX_STANDARD 20
    AUTOMOC ON
)
target_include_directories(list-order-test PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(list-order-test PRIVATE Qt6::Core Qt6::SerialPort anytone-lib)

# Field-level diff of two .atd codeplugs (self-contained, no radio required):
qt_add_executable(codeplug-diff codeplug_diff_tool.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/codeplug_diff.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/codeplug_diff.h
)
set_target_properties(codeplug-diff PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(codeplug-diff PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(codeplug-diff PRIVATE Qt6::Core)

# Headless .atd validation (duplicates, ranges, dangling references, capacity):
qt_add_executable(validate-tool validate_tool.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/codeplug_validator.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/codeplug_validator.h
)
set_target_properties(validate-tool PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(validate-tool PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(validate-tool PRIVATE Qt6::Core)

# Headless talkgroup / repeater / contact import:
qt_add_executable(catalog-import-tool catalog_import_tool.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/catalog_import.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/codeplug_validator.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/catalog_import.h
    ${CMAKE_SOURCE_DIR}/desktop/include/codeplug_validator.h
)
set_target_properties(catalog-import-tool PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(catalog-import-tool PRIVATE
    ${CMAKE_SOURCE_DIR}/desktop/include ${CMAKE_SOURCE_DIR}/anytone-lib/include)
target_link_libraries(catalog-import-tool PRIVATE Qt6::Core Qt6::Network anytone-lib)

# Radius math / RadioID map.json filtering (no network required):
qt_add_executable(nearby-repeaters-test nearby_repeaters_test.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/nearby_repeaters_core.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/catalog_import.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/codeplug_validator.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/nearby_repeaters.h
    ${CMAKE_SOURCE_DIR}/desktop/include/catalog_import.h
    ${CMAKE_SOURCE_DIR}/desktop/include/codeplug_validator.h
)
set_target_properties(nearby-repeaters-test PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(nearby-repeaters-test PRIVATE
    ${CMAKE_SOURCE_DIR}/desktop/include ${CMAKE_SOURCE_DIR}/anytone-lib/include)
target_link_libraries(nearby-repeaters-test PRIVATE Qt6::Core Qt6::Network anytone-lib)

# Headless CSV export aligned with official CPS column names:
qt_add_executable(csv-export-tool csv_export_tool.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/csv.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/codeplug_diff.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/csv_export.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/csv.h
    ${CMAKE_SOURCE_DIR}/desktop/include/csv_export.h
)
set_target_properties(csv-export-tool PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(csv-export-tool PRIVATE
    ${CMAKE_SOURCE_DIR}/desktop/include ${CMAKE_SOURCE_DIR}/anytone-lib/include)
target_link_libraries(csv-export-tool PRIVATE Qt6::Core anytone-lib)

# Headless JSON import/export for .atd codeplugs:
qt_add_executable(json-tool codeplug_json_tool.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/codeplug_json.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/codeplug_json.h
)
set_target_properties(json-tool PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(json-tool PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(json-tool PRIVATE Qt6::Core)

# Read-only radio probe (sends PROGRAM, read and END only):
#   build/tests/serial-peek /dev/ttyACM0 4840000
qt_add_executable(serial-peek serial_peek.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/device.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/device.h
)
set_target_properties(serial-peek PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(serial-peek PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(serial-peek PRIVATE Qt6::Core Qt6::SerialPort anytone-lib)

# Read-only full backup + post-write read-back verification:
qt_add_executable(backup-tool backup_tool.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/backup_manager.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/codeplug_diff.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/device.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/backup_manager.h
    ${CMAKE_SOURCE_DIR}/desktop/include/device.h
)
set_target_properties(backup-tool PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(backup-tool PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(backup-tool PRIVATE Qt6::Core Qt6::SerialPort anytone-lib)

# Contact database restore / check (dry = in-memory, write|verify = radio):
qt_add_executable(contacts-tool contacts_tool.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/device.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/device.h
)
set_target_properties(contacts-tool PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(contacts-tool PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(contacts-tool PRIVATE Qt6::Core Qt6::SerialPort anytone-lib)

# Dialog option persistence (backs up and restores the real settings.ini):
qt_add_executable(settings-test settings_test.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/user_settings.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/user_settings.h
)
set_target_properties(settings-test PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(settings-test PRIVATE
    ${CMAKE_SOURCE_DIR}/desktop/include ${CMAKE_SOURCE_DIR}/anytone-lib/include)
target_link_libraries(settings-test PRIVATE Qt6::Core anytone-lib)

# Every setting must survive saving to .atd and loading again:
qt_add_executable(xml-roundtrip-test xml_roundtrip_test.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/device.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/device.h
)
set_target_properties(xml-roundtrip-test PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(xml-roundtrip-test PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(xml-roundtrip-test PRIVATE Qt6::Core Qt6::SerialPort anytone-lib)

# Both D878UVII power-on display lines must survive the radio encoder:
qt_add_executable(poweron-display-test poweron_display_test.cpp)
set_target_properties(poweron-display-test PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(poweron-display-test PRIVATE ${CMAKE_SOURCE_DIR}/anytone-lib/include)
target_link_libraries(poweron-display-test PRIVATE Qt6::Core anytone-lib)

# D878UVII/D890UV settings decode and encode must use the same memory block:
qt_add_executable(optional-offsets-test optional_settings_offsets_test.cpp)
set_target_properties(optional-offsets-test PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(optional-offsets-test PRIVATE ${CMAKE_SOURCE_DIR}/anytone-lib/include)
target_link_libraries(optional-offsets-test PRIVATE Qt6::Core anytone-lib)

# Decode -> encode -> decode -> encode must be byte-stable for every setting:
qt_add_executable(offset-symmetry-test offset_symmetry_test.cpp
    ${CMAKE_SOURCE_DIR}/desktop/src/device.cpp
    ${CMAKE_SOURCE_DIR}/desktop/include/device.h
)
set_target_properties(offset-symmetry-test PROPERTIES CXX_STANDARD 20 AUTOMOC ON)
target_include_directories(offset-symmetry-test PRIVATE ${CMAKE_SOURCE_DIR}/desktop/include)
target_link_libraries(offset-symmetry-test PRIVATE Qt6::Core Qt6::SerialPort anytone-lib)
