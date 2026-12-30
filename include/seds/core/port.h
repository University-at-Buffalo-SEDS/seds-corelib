/* SEDS CoreLib: the port, the configuration and seds_core_init().
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDS_CORE_PORT_H
#define SEDS_CORE_PORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sedsnet.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- status codes (every corelib call that can fail returns one) ---- */
typedef enum {
    SEDS_CORE_OK = 0,
    SEDS_CORE_ERR_ARG = -1,           /* NULL or out-of-range argument */
    SEDS_CORE_ERR_UNKNOWN_TYPE = -2,  /* a type ID SEDSnet does not know */
    SEDS_CORE_ERR_URGENT_FULL = -3,   /* SEDSnet's urgent table (8 types) is full */
    SEDS_CORE_ERR_SEDSNET = -4,       /* a SEDSnet call refused; see the failure record */
    SEDS_CORE_ERR_NOT_READY = -5,     /* no router yet, or a port function the call needs is missing */
    SEDS_CORE_ERR_LOCK = -6,          /* the port's router lock refused */
    SEDS_CORE_ERR_STORAGE = -7,       /* the port's persist call failed */
    SEDS_CORE_ERR_CORRUPT = -8,       /* stored data present but no copy passes its checks */
    SEDS_CORE_ERR_NOT_FOUND = -9,     /* nothing stored */
    SEDS_CORE_ERR_TOO_BIG = -10,      /* larger than the compile-time limit */
} seds_core_status_t;

/* ---- the port: what corelib needs from the board ----
 * Every pointer is optional. A module that needs a missing one returns
 * SEDS_CORE_ERR_NOT_READY (it never guesses). The port is copied by
 * seds_core_init(); ctx is passed back to every call. */

/* persist_get() return values (anything negative is a storage error). */
#define SEDS_CORE_PERSIST_FOUND 0
#define SEDS_CORE_PERSIST_ABSENT 1

typedef struct {
    void *ctx;

    /* Monotonic clock (never steps). */
    uint64_t (*now_ms)(void *ctx);
    uint64_t (*now_us)(void *ctx);

    /* The router lock (the board's telemetry mutex). Must allow the owner to
     * take it again (ThreadX mutexes do). true = taken / released. NULL: no
     * lock (single thread, or the caller locks). */
    bool (*router_lock)(void *ctx);
    bool (*router_unlock)(void *ctx);

    /* Interrupt mask for a few words of state (PRIMASK save / restore). */
    uint32_t (*crit_enter)(void *ctx);
    void (*crit_exit)(void *ctx, uint32_t saved);

    /* Retained (backup-domain) words. Reserved for the latch helpers of a
     * later version; no v0.1.0 module calls them. */
    bool (*retained_read)(void *ctx, uint8_t word, uint32_t *value);
    bool (*retained_write)(void *ctx, uint8_t word, uint32_t value);

    /* Key/value persistence (usually launchcore_persist). get: *len holds the
     * buffer size on entry and the stored size on return;
     * SEDS_CORE_PERSIST_FOUND, SEDS_CORE_PERSIST_ABSENT or < 0. set: 0 or < 0. */
    int (*persist_get)(void *ctx, uint32_t key, void *buf, size_t *len);
    int (*persist_set)(void *ctx, uint32_t key, const void *buf, size_t len);

    /* Reserved for the watchdog module of a later version. */
    void (*watchdog_refresh)(void *ctx);

    /* Text out (printf, UART, SWD). Not NUL-terminated; len bytes. Used for
     * corelib's own failure reports and seds_core_print_error(). */
    void (*log_sink)(void *ctx, const char *text, size_t len);
} seds_core_port_t;

/* ---- the safety types (see safety.h) ----
 * A constant table of type IDs from the board's schema (sedsnet_config.h).
 * ids[0] is ABORT and is required; the others are the board's urgent
 * commands (flight, valve, actuator, a board-only command...). At most 8
 * entries (SEDSnet's urgent table).
 *
 * An entry of SEDS_CORE_SAFETY_NONE (0) is skipped, so one table can name a
 * type only some builds have; ids[0] == SEDS_CORE_SAFETY_NONE means no ABORT
 * (an error). 0 is SEDSnet's built-in SEDS_DT_TELEMETRY_ERROR, the error
 * string type, which is never a safety type: it must not be urgent, so the
 * skip value can never hide a real safety type. This is the only place
 * corelib gives a type ID of 0 a meaning; LOG and ROUTER send type 0 like
 * any other type. */
#define SEDS_CORE_SAFETY_NONE 0U

typedef struct {
    const uint32_t *ids;
    uint8_t count;
} seds_core_safety_types_t;

/* Declares a file-scope constant table:
 *   SEDS_CORE_SAFETY_TABLE(k_safety, SEDS_DT_ABORT, SEDS_DT_FLIGHT_COMMAND,
 *                          SEDS_DT_VALVE_COMMAND);
 *   ... seds_core_declare_safety_types(&k_safety); */
#define SEDS_CORE_SAFETY_TABLE(name_, ...)                                             \
    static const uint32_t name_##_ids[] = {__VA_ARGS__};                                \
    static const seds_core_safety_types_t name_ = {                                     \
        name_##_ids, (uint8_t)(sizeof(name_##_ids) / sizeof(name_##_ids[0]))}

/* ---- time sync settings (ROUTER module) ----
 * master_priority < 0: this board is a consumer and announces
 * consumer_priority; >= 0: a time source with that priority. */
typedef struct {
    int32_t master_priority;
    uint32_t consumer_priority;
    uint32_t source_timeout_ms;
    uint32_t announce_interval_ms;
    uint32_t request_interval_ms;
} seds_core_timesync_cfg_t;

/* The constants every SEDS board uses today. */
#define SEDS_CORE_TIMESYNC_DEFAULT { -1, 100U, 5000U, 2000U, 2000U }

typedef struct {
    /* Declared by seds_core_init() when declare_safety is true. */
    seds_core_safety_types_t safety;
    bool declare_safety;

    /* seds_core_init() calls seds_core_tuning_no_batch(no_compress) when
     * no_batch is true. */
    bool no_batch;
    bool no_compress;

    /* LOG module: log_enabled false = log calls return SEDS_BAD_ARG (also
     * before seds_core_init()). log_error_type: the error string type, any
     * ID including 0 (SEDSnet's built-in SEDS_DT_TELEMETRY_ERROR, which the
     * defaults use). */
    bool log_enabled;
    uint32_t log_error_type;

    /* Called (router lock held) when a call needs the router and none is set:
     * the board's lazy init. Must call seds_core_set_router() on success.
     * NULL: such calls fail with SEDS_ERR. */
    SedsResult (*router_init)(void *ctx);

    /* ROUTER module. */
    seds_core_timesync_cfg_t timesync;
} seds_core_config_t;

/* Defaults: declare the safety types, no batching, no compression, LOG on
 * with SEDSnet's built-in SEDS_DT_TELEMETRY_ERROR (type 0), the standard
 * time sync. The board still fills .safety:
 *   SEDS_CORE_SAFETY_TABLE(k_safety, SEDS_DT_ABORT, ...);
 *   seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
 *   cfg.safety = k_safety; */
#define SEDS_CORE_CONFIG_DEFAULT                                                       \
    {                                                                                  \
        { NULL, 0U }, true, true, true, true, (uint32_t)SEDS_DT_TELEMETRY_ERROR, NULL, \
        SEDS_CORE_TIMESYNC_DEFAULT                                                     \
    }

/* The usual board: the defaults with its safety table and the error string
 * type from the board's generated sedsnet_config.h. The macros expand in the
 * board's file, so corelib holds no type IDs:
 *   SEDS_CORE_SAFETY_TABLE(k_safety, SEDS_DT_ABORT, SEDS_DT_FLIGHT_COMMAND,
 *                          SEDS_DT_VALVE_COMMAND, SEDS_DT_ACTUATOR_COMMAND);
 *   seds_core_config_t cfg = SEDS_CORE_CONFIG_FROM_SCHEMA(k_safety); */
#define SEDS_CORE_CONFIG_FROM_SCHEMA(safety_table_)                                    \
    {                                                                                  \
        { (safety_table_).ids, (safety_table_).count },                                \
        true, true, true, true, (uint32_t)SEDS_DT_TELEMETRY_ERROR, NULL,               \
        SEDS_CORE_TIMESYNC_DEFAULT                                                     \
    }

/* Copies port and cfg into static storage (both may be stack objects), then
 * declares the safety types and sets the tuning when configured. Stops at
 * the first failure and returns it. With SEDS_CORE_FAIL_REPORT on (the
 * default for host builds) it is also kept in seds_core_last_failure() and
 * written as a line to log_sink, and so are later SAFETY and CRC32
 * failures; off (the default when cross-compiling) the status is all.
 * port NULL = no port functions. cfg NULL = SEDS_CORE_ERR_ARG (a board always
 * names at least its ABORT type). May be called again.
 *
 * Only LOG, PERSIST and ROUTER need it (they use the port), and LOG and
 * ROUTER not when built with SEDS_CORE_PORT_HEADER. SAFETY, CRC32,
 * STAMP and HEALTH work without it and then link none of the core. */
seds_core_status_t seds_core_init(const seds_core_port_t *port, const seds_core_config_t *cfg);

/* The copies seds_core_init() keeps (all zero before the first call). */
const seds_core_port_t *seds_core_port(void);
const seds_core_config_t *seds_core_config(void);

/* The most recent failure, for a health report. status SEDS_CORE_OK = none.
 * type: the type ID involved (0 = none: no failure names
 * SEDS_DT_TELEMETRY_ERROR, as SAFETY skips 0 and LOG reports no types);
 * sedsnet: the SEDSnet result (0 = none).
 * Only with SEDS_CORE_FAIL_REPORT (CMake sets the definition for users of
 * seds::corelib). */
typedef struct {
    seds_core_status_t status;
    uint32_t type;
    int32_t sedsnet;
    uint32_t count; /* failures since boot */
} seds_core_failure_t;
#if !defined(SEDS_CORE_FAIL_REPORT) || SEDS_CORE_FAIL_REPORT
seds_core_failure_t seds_core_last_failure(void);
#endif

/* ---- the router corelib calls use (set by the board after seds_router_new) ---- */
void seds_core_set_router(SedsRouter *router);
SedsRouter *seds_core_router(void);
/* Take / release the port's router lock (true without a lock). */
bool seds_core_router_enter(void);
bool seds_core_router_leave(void);

/* Monotonic ms from the port (0 without now_ms). */
uint64_t seds_core_now_ms(void);

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_PORT_H */
