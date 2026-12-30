/* SEDS CoreLib SAFETY: declare the safety types to SEDSnet (always built).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDS_CORE_SAFETY_H
#define SEDS_CORE_SAFETY_H

#include "seds/core/port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Declares every listed type urgent (seds_dtype_set_scheduling_class(ty, -1)).
 *
 * From SEDSnet 11.1 the urgent table is the only thing that keeps an ABORT
 * (or a command) from being completed by seds_router_complete_reliable(),
 * retired by seds_router_forget_peer() or by a silent owner, and from waiting
 * in a delta batch: SEDSnet drops its rules keyed on the names "ABORT" and
 * "*_COMMAND". Every board calls this (seds_core_init() does, by default).
 *
 * Checks first, then declares: an unknown type (seds_dtype_exists() false),
 * a missing ABORT or more than 8 types declares nothing and returns
 * SEDS_CORE_ERR_UNKNOWN_TYPE / SEDS_CORE_ERR_ARG. A refusal from SEDSnet
 * (urgent table full) returns SEDS_CORE_ERR_URGENT_FULL; the types declared
 * before it stay declared (urgent is the safe side). Declaring a type twice
 * is harmless. The table is process-wide: call it before the first frame;
 * router creation may come before or after.
 *
 * Usable on its own: SAFETY never refers to the port, the configuration or
 * the router, so a board that calls only this (and seds_core_tuning_no_batch)
 * links about 190 bytes. A failure is the returned status plus
 * seds_core_safety_failed_type(); with SEDS_CORE_FAIL_REPORT and after
 * seds_core_init() it is also written to the port's log_sink and kept in
 * seds_core_last_failure(). seds_core_init() calls this with cfg.safety. */
seds_core_status_t seds_core_declare_safety_types(const seds_core_safety_types_t *t);

/* true after seds_core_declare_safety_types() succeeded. */
bool seds_core_safety_declared(void);
/* The type the last failed declaration stopped at (0 = none named; a 0
 * entry, SEDS_CORE_SAFETY_NONE, is skipped and never fails). */
uint32_t seds_core_safety_failed_type(void);

/* Read-modify-write of SEDSnet's runtime tuning: batch_max_delay_ms = 0 (no
 * frame waits for a delta batch) and, with also_no_compress,
 * payload_compress_threshold = SIZE_MAX (no zstd attempt on transmit). Every
 * other field keeps the value read. SEDSnet has no per-type batch wait (not
 * in 11.0.0 nor in the 11.1 branches): urgent types are always exempt from
 * batching, and this switches batching off for everything else, as the
 * boards do today. Failures as for seds_core_declare_safety_types(). */
seds_core_status_t seds_core_tuning_no_batch(bool also_no_compress);

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_SAFETY_H */
