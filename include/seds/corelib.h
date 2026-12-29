/* SEDS CoreLib: the one header a board includes.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 *   #include "sedsnet_config.h"   // the board's schema IDs (SEDS_DT_*)
 *   #include <seds/corelib.h>
 *
 *   seds_core_config_t cfg = SEDS_CORE_CONFIG_FROM_SCHEMA;
 *   if (seds_core_init(&port, &cfg) != SEDS_CORE_OK) { ... fail loudly ... }
 *
 * The module headers come in for every module the build enabled
 * (SEDS_CORE_WITH_<MODULE>, set by CMake on the seds::corelib target). */
#ifndef SEDS_CORELIB_H
#define SEDS_CORELIB_H

#define SEDS_CORE_VERSION_MAJOR 0
#define SEDS_CORE_VERSION_MINOR 1
#define SEDS_CORE_VERSION_PATCH 0
#define SEDS_CORE_VERSION_STRING "0.1.0"

#include "seds/core/port.h"
#include "seds/core/safety.h"

#if defined(SEDS_CORE_WITH_STAMP) && SEDS_CORE_WITH_STAMP
#include "seds/core/stamp.h"
#endif
#if defined(SEDS_CORE_WITH_CRC32) && SEDS_CORE_WITH_CRC32
#include "seds/core/crc32.h"
#endif
#if defined(SEDS_CORE_WITH_LOG) && SEDS_CORE_WITH_LOG
#include "seds/core/log.h"
#endif
#if defined(SEDS_CORE_WITH_PERSIST) && SEDS_CORE_WITH_PERSIST
#include "seds/core/persist.h"
#endif
#if defined(SEDS_CORE_WITH_HEALTH) && SEDS_CORE_WITH_HEALTH
#include "seds/core/health.h"
#endif
#if defined(SEDS_CORE_WITH_ROUTER) && SEDS_CORE_WITH_ROUTER
#include "seds/core/router.h"
#endif

#endif /* SEDS_CORELIB_H */
