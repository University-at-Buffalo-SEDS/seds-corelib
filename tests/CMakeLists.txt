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

set(_seds_core_unit_tests safety safety_standalone stamp_health)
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

# The same library with every size option: LOG through log_bytes_ex, no
# failure texts, a fixed consumer time-sync role, the direct-call CRC32
# (fake_crc32_hw in unit/fake_port.c). Run by the tests that do not read the
# failure texts, plus the tests made for these options.
add_library(seds_corelib_unit_alt STATIC ${SEDS_CORELIB_SOURCES} stub/sedsnet_fake.c unit/fake_port.c)
set_target_properties(seds_corelib_unit_alt PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(seds_corelib_unit_alt PUBLIC "${PROJECT_SOURCE_DIR}/include" stub unit)
target_compile_definitions(seds_corelib_unit_alt PUBLIC ${SEDS_CORELIB_DEFINITIONS}
                           SEDS_CORE_LOG_USE_BYTES=1 SEDS_CORE_FAIL_REPORT=0 SEDS_CORE_TIMESYNC_ROLE=1)
if(SEDS_CORE_WITH_CRC32)
    target_compile_definitions(seds_corelib_unit_alt PUBLIC SEDS_CORE_CRC32_HW=fake_crc32_hw
                               SEDS_CORE_CRC32_DIRECT_TEST=1
                               "SEDS_CORE_CRC32_HW_HEADER=\"${CMAKE_CURRENT_SOURCE_DIR}/unit/fake_crc32_hw.h\"")
endif()
target_compile_options(seds_corelib_unit_alt PUBLIC ${_seds_core_warn} ${_seds_core_san})
target_link_options(seds_corelib_unit_alt PUBLIC ${_seds_core_san})
set(_seds_core_alt_tests log persist router safety_standalone)
if(SEDS_CORE_WITH_CRC32)
    list(APPEND _seds_core_alt_tests crc32_direct)
endif()
foreach(_t IN LISTS _seds_core_alt_tests)
    if(TARGET test_${_t} OR _t STREQUAL "crc32_direct" OR _t STREQUAL "safety_standalone")
        add_executable(test_${_t}_alt unit/test_${_t}.c)
        target_link_libraries(test_${_t}_alt PRIVATE seds_corelib_unit_alt)
        add_test(NAME unit_${_t}_size_options COMMAND test_${_t}_alt)
    endif()
endforeach()

# A third build: a fixed time source, the direct-call CRC32 without a header
# (corelib declares the function), failure texts on.
add_library(seds_corelib_unit_src STATIC ${SEDS_CORELIB_SOURCES} stub/sedsnet_fake.c unit/fake_port.c)
set_target_properties(seds_corelib_unit_src PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(seds_corelib_unit_src PUBLIC "${PROJECT_SOURCE_DIR}/include" stub unit)
target_compile_definitions(seds_corelib_unit_src PUBLIC ${SEDS_CORELIB_DEFINITIONS} SEDS_CORE_TIMESYNC_ROLE=2)
if(SEDS_CORE_WITH_CRC32)
    target_compile_definitions(seds_corelib_unit_src PUBLIC SEDS_CORE_CRC32_HW=fake_crc32_hw
                               SEDS_CORE_CRC32_DIRECT_TEST=1)
endif()
target_compile_options(seds_corelib_unit_src PUBLIC ${_seds_core_warn} ${_seds_core_san})
target_link_options(seds_corelib_unit_src PUBLIC ${_seds_core_san})
set(_seds_core_src_tests safety)
if(SEDS_CORE_WITH_CRC32)
    list(APPEND _seds_core_src_tests crc32_direct)
endif()
if(SEDS_CORE_WITH_ROUTER)
    list(APPEND _seds_core_src_tests router)
endif()
foreach(_t IN LISTS _seds_core_src_tests)
    add_executable(test_${_t}_src unit/test_${_t}.c)
    target_link_libraries(test_${_t}_src PRIVATE seds_corelib_unit_src)
    add_test(NAME unit_${_t}_source_build COMMAND test_${_t}_src)
endforeach()

# A fourth build: LOG and ROUTER bound at build time (SEDS_CORE_PORT_HEADER),
# as the pilot board uses them, no failure reports, a fixed consumer.
add_library(seds_corelib_unit_bound STATIC ${SEDS_CORELIB_SOURCES} stub/sedsnet_fake.c unit/fake_port.c
                                           unit/fake_port_bound.c)
set_target_properties(seds_corelib_unit_bound PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(seds_corelib_unit_bound PUBLIC "${PROJECT_SOURCE_DIR}/include" stub unit)
target_compile_definitions(seds_corelib_unit_bound PUBLIC ${SEDS_CORELIB_DEFINITIONS} SEDS_CORE_FAIL_REPORT=0
                           SEDS_CORE_TIMESYNC_ROLE=1
                           "SEDS_CORE_PORT_HEADER=\"${CMAKE_CURRENT_SOURCE_DIR}/unit/fake_port_bound.h\"")
target_compile_options(seds_corelib_unit_bound PUBLIC ${_seds_core_warn} ${_seds_core_san})
target_link_options(seds_corelib_unit_bound PUBLIC ${_seds_core_san})
set(_seds_core_bound_tests safety_standalone)
if(SEDS_CORE_WITH_LOG)
    list(APPEND _seds_core_bound_tests log)
endif()
if(SEDS_CORE_WITH_ROUTER)
    list(APPEND _seds_core_bound_tests router)
endif()
foreach(_t IN LISTS _seds_core_bound_tests)
    add_executable(test_${_t}_bound unit/test_${_t}.c)
    target_link_libraries(test_${_t}_bound PRIVATE seds_corelib_unit_bound)
    add_test(NAME unit_${_t}_bound_port COMMAND test_${_t}_bound)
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

# build.py's sanitizer environment (Linux and macOS, simulated).
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME build_py_sanitizer_env
             COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_build_env.py")
endif()
