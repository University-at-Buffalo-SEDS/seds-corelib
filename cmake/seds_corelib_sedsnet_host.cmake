# The real SEDSnet host library for the integration test (SEDS_CORELIB_TEST_SEDSNET).
# SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
#
# From SEDS_CORELIB_SEDSNET_SOURCE_DIR when set (a local checkout), else
# fetched at SEDS_CORELIB_SEDSNET_GIT_TAG into .deps/sedsnet-<tag> and reused
# from there. Built as a host library (cargo) with delta batching, so the
# test can show that urgent types never wait in a batch.
include_guard(GLOBAL)

set(SEDSNET_BATCH_DELTA ON CACHE BOOL "Router-owned delta batching per side" FORCE)
set(SEDSNET_ENABLE_C_WRAPPER OFF CACHE BOOL "" FORCE)
set(SEDSNET_ENABLE_CPP_WRAPPER OFF CACHE BOOL "" FORCE)
set(SEDSNET_DEVICE_IDENTIFIER "CORELIB_TEST" CACHE STRING "" FORCE)

if(NOT SEDS_CORELIB_SEDSNET_SOURCE_DIR STREQUAL "")
    get_filename_component(_seds_core_sn "${SEDS_CORELIB_SEDSNET_SOURCE_DIR}" ABSOLUTE)
else()
    string(MAKE_C_IDENTIFIER "${SEDS_CORELIB_SEDSNET_GIT_TAG}" _seds_core_tag_id)
    set(_seds_core_sn "${CMAKE_CURRENT_LIST_DIR}/../.deps/sedsnet-${_seds_core_tag_id}")
    get_filename_component(_seds_core_sn "${_seds_core_sn}" ABSOLUTE)
    if(NOT EXISTS "${_seds_core_sn}/Cargo.toml")
        include(FetchContent)
        if(POLICY CMP0169)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Declare(seds_corelib_sedsnet
            GIT_REPOSITORY https://github.com/Rylan-Meilutis/SEDSnet.git
            GIT_TAG ${SEDS_CORELIB_SEDSNET_GIT_TAG}
            GIT_SHALLOW FALSE
            SOURCE_DIR "${_seds_core_sn}")
        FetchContent_GetProperties(seds_corelib_sedsnet)
        if(NOT seds_corelib_sedsnet_POPULATED)
            FetchContent_Populate(seds_corelib_sedsnet)
        endif()
    endif()
endif()

if(NOT EXISTS "${_seds_core_sn}/C-Headers/sedsnet.h")
    message(FATAL_ERROR "seds-corelib: no SEDSnet at ${_seds_core_sn}")
endif()
add_subdirectory("${_seds_core_sn}" "${CMAKE_BINARY_DIR}/sedsnet-build" EXCLUDE_FROM_ALL)
set(SEDS_CORELIB_SEDSNET_DIR "${_seds_core_sn}" CACHE INTERNAL "SEDSnet used by the integration test")
