# Host tests. SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
set(_seds_core_warn -Wall -Wextra -Werror -Wpedantic -Wshadow -Wstrict-prototypes -Wconversion -Wno-sign-conversion)
set(_seds_core_san "")
if(SEDS_CORELIB_SANITIZE AND NOT MSVC)
    set(_seds_core_san -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
endif()

# The library under test against the recording SEDSnet fake (tests/stub).
add_library(seds_corelib_unit STATIC ${SEDS_CORELIB_SOURCES} stub/sedsnet_fake.c unit/fake_port.c)
set_target_properties(seds_corelib_unit PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(seds_corelib_unit PUBLIC "${PROJECT_SOURCE_DIR}/include" stub unit)
target_compile_definitions(seds_corelib_unit PUBLIC ${SEDS_CORELIB_DEFINITIONS})
target_compile_options(seds_corelib_unit PUBLIC ${_seds_core_warn} ${_seds_core_san})
target_link_options(seds_corelib_unit PUBLIC ${_seds_core_san})

# Every library source also builds with the strict warnings in the real target.
target_compile_options(seds_corelib PRIVATE ${_seds_core_warn})

set(_seds_core_unit_tests safety stamp_health)
if(SEDS_CORE_WITH_CRC32)
    list(APPEND _seds_core_unit_tests crc32)
endif()
if(SEDS_CORE_WITH_LOG)
    list(APPEND _seds_core_unit_tests log)
endif()
if(SEDS_CORE_WITH_PERSIST)
    list(APPEND _seds_core_unit_tests persist)
endif()
if(SEDS_CORE_WITH_ROUTER)
    list(APPEND _seds_core_unit_tests router)
endif()
foreach(_t IN LISTS _seds_core_unit_tests)
    add_executable(test_${_t} unit/test_${_t}.c)
    target_link_libraries(test_${_t} PRIVATE seds_corelib_unit)
    add_test(NAME unit_${_t} COMMAND test_${_t})
endforeach()

# The same library with the two size options (LOG through log_bytes_ex,
# failure reports without texts), for the tests that do not read the texts.
add_library(seds_corelib_unit_alt STATIC ${SEDS_CORELIB_SOURCES} stub/sedsnet_fake.c unit/fake_port.c)
set_target_properties(seds_corelib_unit_alt PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(seds_corelib_unit_alt PUBLIC "${PROJECT_SOURCE_DIR}/include" stub unit)
target_compile_definitions(seds_corelib_unit_alt PUBLIC ${SEDS_CORELIB_DEFINITIONS}
                           SEDS_CORE_LOG_USE_BYTES=1 SEDS_CORE_FAIL_TEXT=0)
target_compile_options(seds_corelib_unit_alt PUBLIC ${_seds_core_warn} ${_seds_core_san})
target_link_options(seds_corelib_unit_alt PUBLIC ${_seds_core_san})
foreach(_t IN ITEMS log persist router)
    if(TARGET test_${_t})
        add_executable(test_${_t}_alt unit/test_${_t}.c)
        target_link_libraries(test_${_t}_alt PRIVATE seds_corelib_unit_alt)
        add_test(NAME unit_${_t}_size_options COMMAND test_${_t}_alt)
    endif()
endforeach()

# The example board file compiles and runs against the fake.
add_executable(example_minimal_board "${PROJECT_SOURCE_DIR}/examples/minimal_board/board_corelib.c"
                                     "${PROJECT_SOURCE_DIR}/examples/minimal_board/example_main.c")
target_include_directories(example_minimal_board PRIVATE "${PROJECT_SOURCE_DIR}/examples/minimal_board")
target_link_libraries(example_minimal_board PRIVATE seds_corelib_unit)
add_test(NAME example_minimal_board COMMAND example_minimal_board)

# A board-like project that pulls corelib in with FetchContent (the README
# snippet), with only some modules, against a stand-in SEDSnet target.
add_test(NAME consumer_fetchcontent
         COMMAND ${CMAKE_COMMAND}
                 -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/consumer
                 -DBINARY=${CMAKE_CURRENT_BINARY_DIR}/consumer-build
                 -DCORELIB=${PROJECT_SOURCE_DIR}
                 -DCC=${CMAKE_C_COMPILER}
                 -DGENERATOR=${CMAKE_GENERATOR}
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/consumer/run.cmake)

# The integration test against the real SEDSnet host library.
if(SEDS_CORELIB_TEST_SEDSNET)
    add_executable(test_sedsnet_safety integration/test_sedsnet_safety.c)
    set_target_properties(test_sedsnet_safety PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    target_compile_options(test_sedsnet_safety PRIVATE -Wall -Wextra -Werror ${_seds_core_san})
    target_link_options(test_sedsnet_safety PRIVATE ${_seds_core_san})
    target_link_libraries(test_sedsnet_safety PRIVATE seds::corelib)
    add_test(NAME integration_sedsnet_safety COMMAND test_sedsnet_safety)
    # The real ABORT name: exit code 77 = skipped while SEDSnet still protects
    # "ABORT" by its name (before 11.1); the program prints why.
    add_test(NAME integration_sedsnet_abort_name COMMAND test_sedsnet_safety abort)
    set_tests_properties(integration_sedsnet_safety integration_sedsnet_abort_name PROPERTIES TIMEOUT 300)
    set_tests_properties(integration_sedsnet_abort_name PROPERTIES SKIP_RETURN_CODE 77)
endif()
