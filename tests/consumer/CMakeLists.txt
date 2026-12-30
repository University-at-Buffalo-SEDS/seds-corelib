# A board-like consumer: FetchContent as in the README, PERSIST off, the size
# options a time-consumer board uses (fixed role, direct-call CRC32 through
# a board header, LOG and ROUTER bound at build time, no failure reports), SEDSnet as a target made before
# corelib. SPDX-License-Identifier: GPL-2.0-only
cmake_minimum_required(VERSION 3.20)
project(corelib_consumer C)

# Stand-in for the board's SEDSnet target (cmake/sedsnet_fetch.cmake).
add_library(sedsnet_stand_in INTERFACE)
target_include_directories(sedsnet_stand_in INTERFACE "${CORELIB}/tests/stub")
add_library(sedsnet::sedsnet ALIAS sedsnet_stand_in)

include(FetchContent)
set(FETCHCONTENT_SOURCE_DIR_SEDS_CORELIB "${CORELIB}")  # a local checkout instead of the pinned commit
FetchContent_Declare(seds_corelib
    GIT_REPOSITORY https://github.com/University-at-Buffalo-SEDS/seds-corelib.git
    GIT_TAG 0000000000000000000000000000000000000000)  # never fetched here
set(SEDS_CORE_WITH_PERSIST OFF)
set(SEDS_CORE_FAIL_REPORT OFF)
set(SEDS_CORE_TIMESYNC_ROLE consumer)
set(SEDS_CORE_CRC32_HW_FN board_crc32_hw)
set(SEDS_CORE_CRC32_HW_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/board_crc32.h")
set(SEDS_CORE_PORT_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/board_port.h")
FetchContent_MakeAvailable(seds_corelib)

if(TARGET test_safety)
    message(FATAL_ERROR "corelib built its tests inside a consumer")
endif()
add_executable(consumer main.c "${CORELIB}/tests/stub/sedsnet_fake.c")
target_include_directories(consumer PRIVATE "${CORELIB}/tests/stub")
target_link_libraries(consumer PRIVATE seds::corelib)
