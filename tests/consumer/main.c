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

int main(void)
{
    fake_reset();
    fake_add_type(7U);
    SEDS_CORE_SAFETY_TABLE(k_safety, 7U);
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    cfg.safety = k_safety;
    cfg.timesync.master_priority = 5; /* ignored: built as a consumer */
    if (seds_core_init(NULL, &cfg) != SEDS_CORE_OK) return 1;
    if (!fake_is_urgent(7U)) return 2;
    /* the direct-call CRC: the header's set-up ran, the unit passed */
    if (seds_core_crc32_install(NULL) != SEDS_CORE_OK || g_board_crc_setups != 1) return 3;
    if (seds_core_crc32_state() != 1U || g_fake.crc_fn != seds_core_crc32) return 4;
    static const uint8_t check[] = "123456789";
    if (seds_core_crc32(0U, check, 9U) != 0xCBF43926U) return 5;
    /* the fixed consumer role */
    if (seds_core_configure_timesync_locked((SedsRouter *)(uintptr_t)0x10) != SEDS_OK) return 6;
    if (g_fake.ts_role != 0U || g_fake.ts_priority != 100U) return 7;
    return 0;
}
