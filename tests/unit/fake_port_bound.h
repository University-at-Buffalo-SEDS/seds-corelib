/* The board header for the build-time port binding (SEDS_CORE_PORT_HEADER).
 * The test functions behind it reach the same fake port the other builds
 * use, so one set of tests runs against both bindings.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef FAKE_PORT_BOUND_H
#define FAKE_PORT_BOUND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sedsnet.h"

bool fake_bound_lock(void);
bool fake_bound_unlock(void);
SedsRouter *fake_bound_router(void);
SedsRouter *fake_bound_router_if_made(void);
void fake_bound_sink(const char *text, size_t len);
uint32_t fake_bound_log_type(void);

#define SEDS_CORE_PORT_ROUTER() fake_bound_router()
#define SEDS_CORE_PORT_ROUTER_IF_MADE() fake_bound_router_if_made()
#define SEDS_CORE_PORT_LOCK() fake_bound_lock()
#define SEDS_CORE_PORT_UNLOCK() fake_bound_unlock()
#define SEDS_CORE_PORT_SINK(text_, len_) fake_bound_sink((text_), (len_))
#define SEDS_CORE_LOG_ERROR_TYPE fake_bound_log_type()
#define SEDS_CORE_PORT_TIMESYNC { -1, 100U, 5000U, 2000U, 2000U }

#endif
