/* Runs the example board file on a host against the test fake of SEDSnet.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "sedsnet_config.h"
#include <seds/corelib.h>

#include "sedsnet_fake.h"

bool board_corelib_init(void);
void board_router_created(SedsRouter *router);
SedsResult log_error_asynchronous(const char *fmt, ...);

int main(void)
{
    fake_reset();
    /* The board's schema without ACTUATOR_COMMAND: init must refuse. */
    fake_add_type(SEDS_DT_ABORT);
    fake_add_type(SEDS_DT_FLIGHT_COMMAND);
    fake_add_type(SEDS_DT_VALVE_COMMAND);
    if (board_corelib_init()) return 1;
    if (fake_urgent_count() != 0) return 2;

    fake_add_type(SEDS_DT_ACTUATOR_COMMAND);
    if (!board_corelib_init()) return 3;
    if (fake_urgent_count() != 4 || g_fake.tuning.batch_max_delay_ms != 0U) return 4;

    board_router_created((SedsRouter *)(uintptr_t)0x10);
    if (log_error_asynchronous("hello %d", 1) != SEDS_OK) return 5;
    if (g_fake.log_calls != 1 || g_fake.log_type != SEDS_DT_TELEMETRY_ERROR || g_fake.log_type != 0U ||
        g_fake.log_len != 7U)
        return 6;
    return 0;
}
