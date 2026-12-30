# SEDS CoreLib: shared application layer for SEDS boards on top of SEDSnet.
# SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
#
# Consumer (board) use: README.md. One static target, seds::corelib, compiled
# with the consumer's toolchain and flags; modules are options so a board
# builds only what it uses.
cmake_minimum_required(VERSION 3.20)
# A board may set the string options below as normal variables before
# FetchContent_MakeAvailable(); with CMP0126 NEW, set(CACHE) keeps them.
if(POLICY CMP0126)
    cmake_policy(SET CMP0126 NEW)
endif()

file(READ "${CMAKE_CURRENT_LIST_DIR}/VERSION" _seds_core_version)
string(STRIP "${_seds_core_version}" _seds_core_version)
project(seds_corelib VERSION ${_seds_core_version} LANGUAGES C)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_seds_core_top ON)
else()
    set(_seds_core_top OFF)
endif()

# ---- modules (SAFETY and the core are always built) ----
option(SEDS_CORE_WITH_STAMP "Network stamp key (header only)" ON)
option(SEDS_CORE_WITH_CRC32 "SEDSnet frame CRC-32 with optional hardware unit" ON)
option(SEDS_CORE_WITH_LOG "Formatted error strings over SEDSnet" ON)
option(SEDS_CORE_WITH_PERSIST "Two-copy records with sequence and CRC (needs CRC32)" ON)
option(SEDS_CORE_WITH_HEALTH "Shared BOARD_HEALTH words and temperature packing (header only)" ON)
option(SEDS_CORE_WITH_ROUTER "Locked SEDSnet wrappers, queue pumps, local Unix time" ON)

option(SEDS_CORE_LOG_USE_BYTES "LOG sends with seds_router_log_bytes_ex (as the FC) instead of log_string_ex" OFF)
if(CMAKE_CROSSCOMPILING)
    set(_seds_core_fail_report_default OFF)
else()
    set(_seds_core_fail_report_default ON)
endif()
option(SEDS_CORE_FAIL_REPORT "Keep failures in seds_core_last_failure() and write them as text lines to log_sink (OFF: the returned status only; smaller). Default OFF when cross-compiling"
       ${_seds_core_fail_report_default})
set(SEDS_CORE_TIMESYNC_ROLE "config" CACHE STRING
    "ROUTER time-sync role: config (run time, from seds_core_config_t), consumer or source (fixed: smaller)")
set_property(CACHE SEDS_CORE_TIMESYNC_ROLE PROPERTY STRINGS config consumer source)
set(SEDS_CORE_CRC32_HW_FN "" CACHE STRING
    "CRC32: the board's hardware CRC function, called by name (no function pointer). Empty: pass it to seds_core_crc32_install()")
set(SEDS_CORE_PORT_HEADER "" CACHE FILEPATH
    "LOG and ROUTER: a board header that binds the router, lock, text sink and log type at build time (no init or port code linked for them)")
set(SEDS_CORE_CRC32_HW_HEADER "" CACHE FILEPATH
    "CRC32 direct call: a board header that defines the function (may be static inline) and optionally SEDS_CORE_CRC32_HW_SETUP()")

if(SEDS_CORE_WITH_PERSIST AND NOT SEDS_CORE_WITH_CRC32)
    message(STATUS "seds-corelib: PERSIST needs CRC32; turning SEDS_CORE_WITH_CRC32 on")
    set(SEDS_CORE_WITH_CRC32 ON CACHE BOOL "SEDSnet frame CRC-32 with optional hardware unit" FORCE)
endif()

# ---- where SEDSnet comes from ----
# Boards: fetch SEDSnet first (cmake/sedsnet_fetch.cmake), so its target exists.
set(SEDS_CORELIB_SEDSNET_TARGET "sedsnet::sedsnet" CACHE STRING
    "SEDSnet target seds::corelib links against (its include path brings sedsnet.h)")
set(SEDS_CORELIB_SEDSNET_INCLUDE_DIR "" CACHE PATH
    "Directory holding sedsnet.h, when no SEDSnet target exists")

option(SEDS_CORELIB_BUILD_TESTS "Build the host unit tests" ${_seds_core_top})
option(SEDS_CORELIB_TEST_SEDSNET "Build the real SEDSnet host library and the integration test" OFF)
set(SEDS_CORELIB_SEDSNET_SOURCE_DIR "" CACHE PATH
    "SEDSnet checkout for the integration test (empty: fetch SEDS_CORELIB_SEDSNET_GIT_TAG)")
set(SEDS_CORELIB_SEDSNET_GIT_TAG "v11.0.0" CACHE STRING "SEDSnet tag or commit for the integration test")
option(SEDS_CORELIB_SANITIZE "ASan and UBSan for the host tests" ${_seds_core_top})

if(SEDS_CORELIB_TEST_SEDSNET AND NOT TARGET ${SEDS_CORELIB_SEDSNET_TARGET})
    include(cmake/seds_corelib_sedsnet_host.cmake)
endif()

set(_seds_core_sources "${CMAKE_CURRENT_LIST_DIR}/src/core.c" "${CMAKE_CURRENT_LIST_DIR}/src/safety.c"
    "${CMAKE_CURRENT_LIST_DIR}/src/report.c")
set(_seds_core_defs "")
foreach(_m STAMP CRC32 LOG PERSIST HEALTH ROUTER)
    if(SEDS_CORE_WITH_${_m})
        list(APPEND _seds_core_defs SEDS_CORE_WITH_${_m}=1)
    endif()
endforeach()
if(SEDS_CORE_WITH_CRC32)
    list(APPEND _seds_core_sources "${CMAKE_CURRENT_LIST_DIR}/src/crc32.c")
endif()
if(SEDS_CORE_WITH_LOG)
    list(APPEND _seds_core_sources "${CMAKE_CURRENT_LIST_DIR}/src/log.c")
endif()
if(SEDS_CORE_WITH_PERSIST)
    list(APPEND _seds_core_sources "${CMAKE_CURRENT_LIST_DIR}/src/persist.c")
endif()
if(SEDS_CORE_WITH_ROUTER)
    list(APPEND _seds_core_sources "${CMAKE_CURRENT_LIST_DIR}/src/router.c")
endif()
set(SEDS_CORELIB_SOURCES ${_seds_core_sources} CACHE INTERNAL "seds-corelib sources of the enabled modules")
set(SEDS_CORELIB_DEFINITIONS ${_seds_core_defs} CACHE INTERNAL "seds-corelib module definitions")

add_library(seds_corelib STATIC ${_seds_core_sources})
add_library(seds::corelib ALIAS seds_corelib)
set_target_properties(seds_corelib PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(seds_corelib PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_definitions(seds_corelib PUBLIC ${_seds_core_defs})
if(SEDS_CORE_LOG_USE_BYTES)
    target_compile_definitions(seds_corelib PRIVATE SEDS_CORE_LOG_USE_BYTES=1)
endif()
if(SEDS_CORE_TIMESYNC_ROLE STREQUAL "consumer")
    target_compile_definitions(seds_corelib PRIVATE SEDS_CORE_TIMESYNC_ROLE=1)
elseif(SEDS_CORE_TIMESYNC_ROLE STREQUAL "source")
    target_compile_definitions(seds_corelib PRIVATE SEDS_CORE_TIMESYNC_ROLE=2)
elseif(NOT SEDS_CORE_TIMESYNC_ROLE STREQUAL "config")
    message(FATAL_ERROR "SEDS_CORE_TIMESYNC_ROLE must be config, consumer or source")
endif()
if(NOT SEDS_CORE_CRC32_HW_FN STREQUAL "")
    target_compile_definitions(seds_corelib PRIVATE SEDS_CORE_CRC32_HW=${SEDS_CORE_CRC32_HW_FN})
endif()
if(NOT SEDS_CORE_PORT_HEADER STREQUAL "")
    target_compile_definitions(seds_corelib PRIVATE "SEDS_CORE_PORT_HEADER=\"${SEDS_CORE_PORT_HEADER}\"")
endif()
if(NOT SEDS_CORE_CRC32_HW_HEADER STREQUAL "")
    if(SEDS_CORE_CRC32_HW_FN STREQUAL "")
        message(FATAL_ERROR "SEDS_CORE_CRC32_HW_HEADER needs SEDS_CORE_CRC32_HW_FN")
    endif()
    target_compile_definitions(seds_corelib PRIVATE "SEDS_CORE_CRC32_HW_HEADER=\"${SEDS_CORE_CRC32_HW_HEADER}\"")
endif()
if(NOT SEDS_CORE_FAIL_REPORT)
    target_compile_definitions(seds_corelib PUBLIC SEDS_CORE_FAIL_REPORT=0)
endif()

if(TARGET ${SEDS_CORELIB_SEDSNET_TARGET})
    target_link_libraries(seds_corelib PUBLIC ${SEDS_CORELIB_SEDSNET_TARGET})
    if(TARGET sedsnet_build)
        add_dependencies(seds_corelib sedsnet_build)
    endif()
elseif(NOT SEDS_CORELIB_SEDSNET_INCLUDE_DIR STREQUAL "")
    target_include_directories(seds_corelib PUBLIC "${SEDS_CORELIB_SEDSNET_INCLUDE_DIR}")
elseif(SEDS_CORELIB_BUILD_TESTS)
    # Stand-alone test build without SEDSnet: compile against the test header.
    target_include_directories(seds_corelib PUBLIC "${CMAKE_CURRENT_LIST_DIR}/tests/stub")
else()
    message(FATAL_ERROR "seds-corelib: no SEDSnet. Make SEDSnet available first (target "
                        "${SEDS_CORELIB_SEDSNET_TARGET}) or set SEDS_CORELIB_SEDSNET_INCLUDE_DIR.")
endif()

if(SEDS_CORELIB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
