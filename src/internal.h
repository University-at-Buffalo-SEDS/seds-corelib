/* SEDS CoreLib internals shared by the module sources.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDS_CORE_INTERNAL_H
#define SEDS_CORE_INTERNAL_H

#include "seds/core/port.h"

extern seds_core_port_t seds_core__port;
extern seds_core_config_t seds_core__cfg;
extern SedsRouter *seds_core__router;

/* Records the failure, writes "seds_core: <what> (<status>) type=0x........
 * sedsnet=<n>\r\n" to the port's log_sink and returns status. Call it through
 * SEDS_CORE_FAIL(): with SEDS_CORE_FAIL_TEXT=0 the <what> texts are left out
 * of the image (the status number, type and SEDSnet code are still written). */
seds_core_status_t seds_core__fail(seds_core_status_t status, const char *what, uint32_t type,
                                   int32_t sedsnet);

#ifndef SEDS_CORE_FAIL_TEXT
#define SEDS_CORE_FAIL_TEXT 1
#endif
#if SEDS_CORE_FAIL_TEXT
#define SEDS_CORE_FAIL(status_, what_, type_, sedsnet_) seds_core__fail((status_), (what_), (type_), (sedsnet_))
#else
#define SEDS_CORE_FAIL(status_, what_, type_, sedsnet_) seds_core__fail((status_), "failed", (type_), (sedsnet_))
#endif

/* Writes text to the port's log_sink, if there is one. */
void seds_core__sink(const char *text, size_t len);

/* The router, made by the board's router_init when none is set (lock held).
 * NULL when there is none. */
SedsRouter *seds_core__ensure_router(void);

#endif /* SEDS_CORE_INTERNAL_H */
