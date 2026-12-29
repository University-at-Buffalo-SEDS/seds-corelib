/* SEDS CoreLib internals shared by the module sources.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDS_CORE_INTERNAL_H
#define SEDS_CORE_INTERNAL_H

#include "seds/core/port.h"

#if defined(__GNUC__) || defined(__clang__)
#define SEDS_CORE_NOINLINE __attribute__((noinline))
#else
#define SEDS_CORE_NOINLINE
#endif

extern seds_core_port_t seds_core__port;
extern seds_core_config_t seds_core__cfg;
extern SedsRouter *seds_core__router;

/* Records the failure, writes "seds_core: <what> (<status>) type=0x........
 * sedsnet=<n>\r\n" to the port's log_sink and returns status (core.c; only
 * with SEDS_CORE_FAIL_REPORT). */
seds_core_status_t seds_core__fail(seds_core_status_t status, const char *what, uint32_t type,
                                   int32_t sedsnet);

/* Modules that must not pull in the core (SAFETY, CRC32) report through this
 * pointer, which seds_core_init() sets to seds_core__fail. NULL (a board that
 * uses those modules without seds_core_init()): the status is only returned. */
typedef seds_core_status_t (*seds_core__report_fn)(seds_core_status_t status, const char *what, uint32_t type,
                                                   int32_t sedsnet);
extern seds_core__report_fn seds_core__report;

static inline seds_core_status_t seds_core__report_fail(seds_core_status_t status, const char *what, uint32_t type,
                                                        int32_t sedsnet)
{
    return seds_core__report != NULL ? seds_core__report(status, what, type, sedsnet) : status;
}

/* SEDS_CORE_FAIL_REPORT=0 (the default for cross builds): no failure
 * record, no texts, no line to log_sink; a failure is the returned status
 * (and seds_core_safety_failed_type() for SAFETY). 1 (host builds): kept in
 * seds_core_last_failure() and written as "seds_core: <what> ..." to the
 * port's log_sink. */
#ifndef SEDS_CORE_FAIL_REPORT
#define SEDS_CORE_FAIL_REPORT 1
#endif
#if SEDS_CORE_FAIL_REPORT
#define SEDS_CORE_FAIL(status_, what_, type_, sedsnet_) seds_core__report_fail((status_), (what_), (type_), (sedsnet_))
#else
#define SEDS_CORE_FAIL(status_, what_, type_, sedsnet_) ((void)(what_), (void)(type_), (void)(sedsnet_), (status_))
#endif

/* Writes text to the port's log_sink, if there is one. */
void seds_core__sink(const char *text, size_t len);

/* The router, made by the board's router_init when none is set (lock held).
 * NULL when there is none. */
SedsRouter *seds_core__ensure_router(void);

#endif /* SEDS_CORE_INTERNAL_H */
