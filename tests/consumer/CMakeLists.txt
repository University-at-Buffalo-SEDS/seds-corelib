# A board-like consumer: FetchContent as in the README, some modules off,
# SEDSnet as a target made before corelib. SPDX-License-Identifier: GPL-2.0-only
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
set(SEDS_CORE_WITH_ROUTER OFF)
set(SEDS_CORE_WITH_PERSIST OFF)
set(SEDS_CORE_WITH_CRC32 OFF)
FetchContent_MakeAvailable(seds_corelib)

if(TARGET test_safety)
    message(FATAL_ERROR "corelib built its tests inside a consumer")
endif()
add_executable(consumer main.c "${CORELIB}/tests/stub/sedsnet_fake.c")
target_include_directories(consumer PRIVATE "${CORELIB}/tests/stub")
target_link_libraries(consumer PRIVATE seds::corelib)
