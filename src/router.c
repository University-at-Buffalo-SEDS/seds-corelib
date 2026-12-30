/* SEDS CoreLib ROUTER: locked wrappers, queue pumps, local Unix time.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * The bodies are the ones identical on all seven boards' telemetry.c, with
 * the board's g_router and telemetry_router_enter/leave replaced by the
 * port. */
#include "seds/core/router.h"

#include <string.h>

#include "internal.h"

#ifndef SEDS_CORE_TIMESYNC_ROLE
#define SEDS_CORE_TIMESYNC_ROLE 0
#endif
#ifdef SEDS_CORE_PORT_HEADER
static const seds_core_timesync_cfg_t k_timesync = SEDS_CORE_PORT_TIMESYNC;
#define TIMESYNC() (&k_timesync)
#else
#define TIMESYNC() (&seds_core__cfg.timesync)
#endif

#define TIMESYNC_ROLE_CONSUMER 0U
#define TIMESYNC_ROLE_SOURCE 1U

static uint64_t s_local_unix_ms;
static bool s_local_unix_valid;
#if SEDS_CORE_TIMESYNC_ROLE != 1
/* Set by seds_core_set_unix_time_ms() only, so a board that never sets a local
 * time (every time consumer) links none of the date code. */
static SedsResult (*s_apply_local)(SedsRouter *router);
#endif

static SedsElemKind kind_from_elem_size(size_t elem_size)
{
    return (elem_size == 4U || elem_size == 8U) ? SEDS_EK_FLOAT : SEDS_EK_UNSIGNED;
}

/* The lock-enter / call / lock-leave frame every wrapper shares. */
#define LOCKED(call_)                                                   \
    do {                                                                \
        if (!SEDS_CORE__ENTER()) return SEDS_BAD_ARG;                  \
        SedsResult result_ = (call_);                                  \
        if (!SEDS_CORE__LEAVE() && result_ == SEDS_OK) return SEDS_ERR; \
        return result_;                                                 \
    } while (0)

static SedsResult log_typed_locked(SedsDataType type, const void *data, size_t count, size_t elem_size,
                                   bool queue)
{
    if (data == NULL || count == 0U || elem_size == 0U) return SEDS_BAD_ARG;
    SedsRouter *router = SEDS_CORE__ROUTER();
    if (router == NULL) return SEDS_ERR;
    /* The legacy pair the boards already link (no second symbol on a board). */
    return queue ? seds_router_log_queue_typed(router, type, data, count, elem_size, kind_from_elem_size(elem_size))
                 : seds_router_log_typed(router, type, data, count, elem_size, kind_from_elem_size(elem_size));
}

SedsResult seds_core_log_typed(SedsDataType type, const void *data, size_t count, size_t elem_size, bool queue)
{
    LOCKED(log_typed_locked(type, data, count, elem_size, queue));
}

static SedsResult log_string_locked(SedsDataType type, const char *str, bool queue)
{
    if (str == NULL) return SEDS_BAD_ARG;
    SedsRouter *router = SEDS_CORE__ROUTER();
    if (router == NULL) return SEDS_ERR;
    return seds_router_log_string_ex(router, type, str, strlen(str), NULL, queue ? 1 : 0);
}

SedsResult seds_core_log_string(SedsDataType type, const char *str, bool queue)
{
    LOCKED(log_string_locked(type, str, queue));
}

typedef enum { PUMP_TX, PUMP_RX, PUMP_TX_TIMEOUT, PUMP_RX_TIMEOUT } pump_t;

static SedsResult pump_locked(pump_t which, uint32_t timeout_ms)
{
    SedsRouter *router = SEDS_CORE__ROUTER();
    if (router == NULL) return SEDS_ERR;
    switch (which) {
    case PUMP_TX: return seds_router_process_tx_queue(router);
    case PUMP_RX: return seds_router_process_rx_queue(router);
    case PUMP_TX_TIMEOUT: return seds_router_process_tx_queue_with_timeout(router, timeout_ms);
    default: return seds_router_process_rx_queue_with_timeout(router, timeout_ms);
    }
}

/* One out-of-line lock frame for the four pumps; each public pump is a tail
 * call into it. */
SEDS_CORE_NOINLINE static SedsResult pump(pump_t which, uint32_t timeout_ms)
{
    LOCKED(pump_locked(which, timeout_ms));
}

SedsResult seds_core_dispatch_tx(void) { return pump(PUMP_TX, 0U); }
SedsResult seds_core_process_rx(void) { return pump(PUMP_RX, 0U); }
SedsResult seds_core_dispatch_tx_timeout(uint32_t timeout_ms) { return pump(PUMP_TX_TIMEOUT, timeout_ms); }
SedsResult seds_core_process_rx_timeout(uint32_t timeout_ms) { return pump(PUMP_RX_TIMEOUT, timeout_ms); }

/* ---- time ---- */

bool seds_core_unix_ms_to_utc(uint64_t unix_ms, seds_core_utc_t *out)
{
    static const uint16_t days_before_month[12] = {0U, 31U, 59U, 90U, 120U, 151U,
                                                   181U, 212U, 243U, 273U, 304U, 334U};
    if (out == NULL) return false;
    const uint64_t whole_seconds = unix_ms / 1000ULL;
    uint64_t days = whole_seconds / 86400ULL;
    const uint32_t seconds_of_day = (uint32_t)(whole_seconds % 86400ULL);
    int32_t y = 1970;

    for (;;) {
        const uint32_t yu = (uint32_t)y;
        const bool leap = (yu % 4U) == 0U && ((yu % 100U) != 0U || (yu % 400U) == 0U);
        const uint32_t days_in_year = leap ? 366U : 365U;
        if (days < days_in_year) {
            const uint32_t day_of_year = (uint32_t)days;
            for (uint8_t m = 1U; m <= 12U; ++m) {
                /* In a leap year February ends a day later and every later
                 * month starts a day later. (The boards' copy added the day
                 * from March on only, so 29 February came out as "March 0".) */
                uint32_t month_start = days_before_month[m - 1U];
                uint32_t month_end = (m < 12U) ? days_before_month[m] : days_in_year;
                if (leap && m > 2U) month_start += 1U;
                if (leap && m >= 2U && m < 12U) month_end += 1U;
                if (day_of_year < month_end) {
                    out->year = y;
                    out->month = m;
                    out->day = (uint8_t)(day_of_year - month_start + 1U);
                    out->hour = (uint8_t)(seconds_of_day / 3600U);
                    out->minute = (uint8_t)((seconds_of_day % 3600U) / 60U);
                    out->second = (uint8_t)(seconds_of_day % 60U);
                    out->millisecond = (uint16_t)(unix_ms % 1000ULL);
                    return true;
                }
            }
            return false; /* not reached */
        }
        days -= days_in_year;
        ++y;
    }
}

/* SEDS_CORE_TIMESYNC_ROLE (CMake SEDS_CORE_TIMESYNC_ROLE): 0 = from the
 * configuration at run time, 1 = always a consumer, 2 = always a source. A
 * fixed role lets the compiler drop the other role's code, as the boards'
 * compile-time TELEMETRY_TIMESYNC_MASTER_PRIO does. */
#if SEDS_CORE_TIMESYNC_ROLE == 1
#define timesync_is_source() false
#elif SEDS_CORE_TIMESYNC_ROLE == 2
#define timesync_is_source() true
#else
static bool timesync_is_source(void) { return TIMESYNC()->master_priority >= 0; }
#endif

#if SEDS_CORE_TIMESYNC_ROLE != 1
static SedsResult apply_local_unix_time_locked(SedsRouter *router)
{
    seds_core_utc_t t;
    if (router == NULL || !timesync_is_source() || !s_local_unix_valid) return SEDS_OK;
    if (!seds_core_unix_ms_to_utc(s_local_unix_ms, &t)) return SEDS_BAD_ARG;
    return seds_router_set_local_network_datetime_millis(router, t.year, t.month, t.day, t.hour, t.minute,
                                                         t.second, t.millisecond);
}
#endif

SedsResult seds_core_configure_timesync_locked(SedsRouter *router)
{
    if (router == NULL) return SEDS_BAD_ARG;
    const seds_core_timesync_cfg_t *ts = TIMESYNC();
    const bool source = timesync_is_source();
    const SedsResult result = seds_router_configure_timesync(
        router, true, source ? TIMESYNC_ROLE_SOURCE : TIMESYNC_ROLE_CONSUMER,
        source ? (uint64_t)ts->master_priority : (uint64_t)ts->consumer_priority, (uint64_t)ts->source_timeout_ms,
        (uint64_t)ts->announce_interval_ms, (uint64_t)ts->request_interval_ms);
#if SEDS_CORE_TIMESYNC_ROLE == 1
    return result;
#else
    if (result != SEDS_OK || s_apply_local == NULL) return result;
    return s_apply_local(router);
#endif
}

uint64_t seds_core_unix_ms(void)
{
    if (!SEDS_CORE__ENTER()) return 0U;
    uint64_t unix_ms = 0U;
    SedsRouter *router = SEDS_CORE__ROUTER_IF_MADE();
    if (router == NULL || seds_router_get_network_time_ms(router, &unix_ms) != SEDS_OK) {
        unix_ms = (timesync_is_source() && s_local_unix_valid) ? s_local_unix_ms : 0U;
    }
    if (!SEDS_CORE__LEAVE()) return 0U;
    return unix_ms;
}

void seds_core_set_unix_time_ms(uint64_t unix_ms)
{
    if (!SEDS_CORE__ENTER()) return;
    s_local_unix_ms = unix_ms;
    s_local_unix_valid = unix_ms != 0U;
#if SEDS_CORE_TIMESYNC_ROLE != 1 /* a fixed consumer never hands a local time to the router */
    s_apply_local = apply_local_unix_time_locked;
    SedsRouter *router = SEDS_CORE__ROUTER_IF_MADE();
    if (router != NULL) (void)apply_local_unix_time_locked(router);
#endif
    (void)SEDS_CORE__LEAVE();
}
