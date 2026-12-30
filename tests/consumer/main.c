/* SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include <seds/corelib.h>

#include "sedsnet_fake.h"

#if defined(SEDS_CORE_WITH_PERSIST) || defined(SEDS_CORE_PERSIST_H)
#error "PERSIST was turned off"
#endif
#if !defined(SEDS_CORE_LOG_H) || !defined(SEDS_CORE_STAMP_H) || !defined(SEDS_CORE_HEALTH_H) || \
    !defined(SEDS_CORE_ROUTER_H) || !defined(SEDS_CORE_CRC32_H)
#error "the other modules stay on by default"
#endif
#if !defined(SEDS_CORE_FAIL_REPORT) || SEDS_CORE_FAIL_REPORT != 0
#error "SEDS_CORE_FAIL_REPORT=OFF reaches the users of seds::corelib"
#endif

int g_board_crc_setups;
SedsRouter *g_board_router;
int g_board_locks;
static int s_uart_bytes;
bool board_lock(void) { return ++g_board_locks > 0; }
bool board_unlock(void) { return --g_board_locks >= 0; }
void board_uart(const char *text, size_t len) { (void)text; s_uart_bytes += (int)len; }

int main(void)
{
    fake_reset();
    fake_add_type(7U);
    SEDS_CORE_SAFETY_TABLE(k_safety, 7U);
    /* SAFETY without init: the pilot board's way */
    if (seds_core_declare_safety_types(&k_safety) != SEDS_CORE_OK) return 1;
    if (!fake_is_urgent(7U)) return 2;
    if (seds_core_tuning_no_batch(true) != SEDS_CORE_OK) return 1;
    /* LOG bound at build time: the board's router, lock and type, no init */
    if (seds_core_log_error(false, "x %d", 1) != SEDS_ERR) return 8; /* no router yet */
    g_board_router = (SedsRouter *)(uintptr_t)0x10;
    if (seds_core_log_error(false, "x %d", 12) != SEDS_OK) return 9;
    if (g_fake.log_type != 9U || g_fake.log_len != 4U || g_fake.log_router != g_board_router) return 10;
    if (g_board_locks != 0) return 11;
    (void)seds_core_print_error(SEDS_ERR);
    if (s_uart_bytes == 0) return 12;
    /* the direct-call CRC: the header's set-up ran, the unit passed */
    if (seds_core_crc32_install(NULL) != SEDS_CORE_OK || g_board_crc_setups != 1) return 3;
    if (seds_core_crc32_state() != 1U || g_fake.crc_fn != seds_core_crc32) return 4;
    static const uint8_t check[] = "123456789";
    if (seds_core_crc32(0U, check, 9U) != 0xCBF43926U) return 5;
    /* the fixed consumer role */
    if (seds_core_configure_timesync_locked(g_board_router) != SEDS_OK) return 6;
    if (g_fake.ts_role != 0U || g_fake.ts_priority != 100U) return 7;
    return 0;
}
