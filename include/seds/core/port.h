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
 * Type IDs from the board's schema (sedsnet_config.h). abort is required;
 * 0 elsewhere = this board has no such type. extra: further types to declare
 * urgent (e.g. a board-only command). */
typedef struct {
    uint32_t abort;
    uint32_t flight_command;
    uint32_t valve_command;
    uint32_t actuator_command;
    const uint32_t *extra;
    uint8_t extra_count;
} seds_core_safety_types_t;

/* The four standard types by their generated schema macros, for a board
 * whose sedsnet_config.h defines all four. */
#define SEDS_CORE_SAFETY_TYPES(abort_, flight_, valve_, actuator_) \
    { (uint32_t)(abort_), (uint32_t)(flight_), (uint32_t)(valve_), (uint32_t)(actuator_), NULL, 0U }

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

    /* LOG module: the board's error string type (SEDS_DT_TELEMETRY_ERROR).
     * 0 = log calls return SEDS_BAD_ARG. */
    uint32_t log_error_type;

    /* Called (router lock held) when a call needs the router and none is set:
     * the board's lazy init. Must call seds_core_set_router() on success.
     * NULL: such calls fail with SEDS_ERR. */
    SedsResult (*router_init)(void *ctx);

    /* ROUTER module. */
    seds_core_timesync_cfg_t timesync;
} seds_core_config_t;

/* Defaults: declare the safety types, no batching, no compression, the
 * standard time sync. The board still fills .safety and .log_error_type:
 *   seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
 *   cfg.safety = (seds_core_safety_types_t)SEDS_CORE_SAFETY_TYPES(...); */
#define SEDS_CORE_CONFIG_DEFAULT                                     \
    {                                                                \
        { 0U, 0U, 0U, 0U, NULL, 0U }, true, true, true, 0U, NULL,    \
        SEDS_CORE_TIMESYNC_DEFAULT                                   \
    }

/* The usual board: the defaults with the type IDs taken from the board's
 * generated sedsnet_config.h (SEDS_DT_ABORT, SEDS_DT_FLIGHT_COMMAND,
 * SEDS_DT_VALVE_COMMAND, SEDS_DT_ACTUATOR_COMMAND, SEDS_DT_TELEMETRY_ERROR).
 * The macros expand in the board's file, so corelib holds no type IDs:
 *   seds_core_config_t cfg = SEDS_CORE_CONFIG_FROM_SCHEMA;
 * A board without one of those types fills .safety itself. */
#define SEDS_CORE_CONFIG_FROM_SCHEMA                                                   \
    {                                                                                  \
        SEDS_CORE_SAFETY_TYPES(SEDS_DT_ABORT, SEDS_DT_FLIGHT_COMMAND,                  \
                               SEDS_DT_VALVE_COMMAND, SEDS_DT_ACTUATOR_COMMAND),       \
        true, true, true, (uint32_t)SEDS_DT_TELEMETRY_ERROR, NULL,                     \
        SEDS_CORE_TIMESYNC_DEFAULT                                                     \
    }

/* Copies port and cfg into static storage (both may be stack objects), then
 * declares the safety types and sets the tuning when configured. Stops at
 * the first failure and returns it (also reported through log_sink and
 * seds_core_last_failure()). port NULL = no port functions. cfg NULL =
 * defaults (which fail: no ABORT type given). May be called again. */
seds_core_status_t seds_core_init(const seds_core_port_t *port, const seds_core_config_t *cfg);

/* The copies seds_core_init() keeps (all zero before the first call). */
const seds_core_port_t *seds_core_port(void);
const seds_core_config_t *seds_core_config(void);

/* The most recent failure, for a health report. status SEDS_CORE_OK = none.
 * type: the type ID involved (0 = none); sedsnet: the SEDSnet result (0 = none). */
typedef struct {
    seds_core_status_t status;
    uint32_t type;
    int32_t sedsnet;
    uint32_t count; /* failures since boot */
} seds_core_failure_t;
seds_core_failure_t seds_core_last_failure(void);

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
