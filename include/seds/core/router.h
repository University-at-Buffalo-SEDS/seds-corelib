/* SEDS CoreLib ROUTER: the locked SEDSnet call wrappers, queue pumps and the
 * local Unix time every board carries.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * Every wrapper takes the port's router lock, runs the board's router_init
 * when no router is set yet, and keeps the boards' result convention:
 * SEDS_BAD_ARG when the lock is refused, SEDS_ERR when no router can be made
 * or the lock is not released after a successful call. */
#ifndef SEDS_CORE_ROUTER_H
#define SEDS_CORE_ROUTER_H

#include <stdbool.h>
#include <stdint.h>

#include "seds/core/port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* seds_router_log_typed (queue false) or seds_router_log_queue_typed, with
 * the element kind the boards use: 4- and
 * 8-byte elements are floats, everything else unsigned. queue false = send
 * now. Replaces log_telemetry_{a,}synchronous. */
SedsResult seds_core_log_typed(SedsDataType type, const void *data, size_t count, size_t elem_size,
                               bool queue);
/* seds_router_log_string_ex (strlen(str) bytes). Replaces
 * log_telemetry_string_asynchronous (queue false). */
SedsResult seds_core_log_string(SedsDataType type, const char *str, bool queue);

/* seds_router_process_{tx,rx}_queue[_with_timeout] (dispatch_tx_queue,
 * process_rx_queue and their _timeout forms). */
SedsResult seds_core_dispatch_tx(void);
SedsResult seds_core_process_rx(void);
SedsResult seds_core_dispatch_tx_timeout(uint32_t timeout_ms);
SedsResult seds_core_process_rx_timeout(uint32_t timeout_ms);

/* ---- time ---- */
typedef struct {
    int32_t year;
    uint8_t month, day, hour, minute, second;
    uint16_t millisecond;
} seds_core_utc_t;

/* Unix ms to a UTC date (proleptic Gregorian). false for out NULL. */
bool seds_core_unix_ms_to_utc(uint64_t unix_ms, seds_core_utc_t *out);

/* Configures the router's time sync from the configuration (role and
 * priority from master_priority) and, on a time source with a local time
 * set, hands that time to the router. Caller holds the router lock. */
SedsResult seds_core_configure_timesync_locked(SedsRouter *router);

/* Network time in Unix ms; on a time source without network time, the local
 * time set below; 0 when unknown. Takes the router lock (0 if refused). */
uint64_t seds_core_unix_ms(void);
/* The local Unix time (0 = none) of a time source (RTC, GPS); handed to the
 * router at once when one is set. Takes the router lock. */
void seds_core_set_unix_time_ms(uint64_t unix_ms);

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_ROUTER_H */
