/* SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include <seds/corelib.h>

#include "sedsnet_fake.h"

#if defined(SEDS_CORE_WITH_ROUTER) || defined(SEDS_CORE_ROUTER_H)
#error "ROUTER was turned off"
#endif
#if defined(SEDS_CORE_CRC32_H) || defined(SEDS_CORE_PERSIST_H)
#error "CRC32 and PERSIST were turned off"
#endif
#if !defined(SEDS_CORE_LOG_H) || !defined(SEDS_CORE_STAMP_H) || !defined(SEDS_CORE_HEALTH_H)
#error "LOG, STAMP and HEALTH stay on by default"
#endif

int main(void)
{
    fake_reset();
    fake_add_type(7U);
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    cfg.safety.abort = 7U;
    if (seds_core_init(NULL, &cfg) != SEDS_CORE_OK) return 1;
    return fake_is_urgent(7U) ? 0 : 2;
}
