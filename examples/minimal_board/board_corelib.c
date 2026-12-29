/* Example: what a board adds to use corelib (one include, one init).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * On a board the port functions wrap ThreadX and the HAL; here they are
 * plain C so the example runs on a host. */
#include "sedsnet_config.h" /* the board's generated schema IDs (SEDS_DT_*) */
#include <seds/corelib.h>

#include <stdio.h>

static bool board_lock(void *ctx)
{
    (void)ctx; /* tx_mutex_get(&g_telemetry_mutex, TX_WAIT_FOREVER) == TX_SUCCESS */
    return true;
}

static bool board_unlock(void *ctx)
{
    (void)ctx; /* tx_mutex_put(&g_telemetry_mutex) == TX_SUCCESS */
    return true;
}

static uint64_t board_now_ms(void *ctx)
{
    (void)ctx; /* the ThreadX tick in ms */
    return 0U;
}

static void board_log(void *ctx, const char *text, size_t len)
{
    (void)ctx; /* printf / UART / SWD */
    fwrite(text, 1, len, stdout);
}

/* The board's safety types: a constant table from its schema. */
SEDS_CORE_SAFETY_TABLE(k_safety, SEDS_DT_ABORT, SEDS_DT_FLIGHT_COMMAND, SEDS_DT_VALVE_COMMAND,
                       SEDS_DT_ACTUATOR_COMMAND);

/* A board that takes only SAFETY needs no port and no seds_core_init():
 *   if (seds_core_declare_safety_types(&k_safety) != SEDS_CORE_OK) stop;
 *   (void)seds_core_tuning_no_batch(true);
 * The failed type is seds_core_safety_failed_type(). */

/* Called from main() before the router is made (the urgent table is
 * process-wide). Returns false when the board must not go on: a board that
 * cannot declare ABORT urgent stops here and says so. */
bool board_corelib_init(void)
{
    const seds_core_port_t port = {
        .now_ms = board_now_ms,
        .router_lock = board_lock,
        .router_unlock = board_unlock,
        .log_sink = board_log,
    };
    seds_core_config_t cfg = SEDS_CORE_CONFIG_FROM_SCHEMA(k_safety);
    return seds_core_init(&port, &cfg) == SEDS_CORE_OK;
}

/* After seds_router_new(): */
void board_router_created(SedsRouter *router)
{
    seds_core_set_router(router);
    (void)seds_core_configure_timesync_locked(router);
}

/* The board's old API, kept as thin wrappers while its tests still call it. */
SedsResult log_error_asynchronous(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const SedsResult result = seds_core_log_error_v(true, fmt, args);
    va_end(args);
    return result;
}
