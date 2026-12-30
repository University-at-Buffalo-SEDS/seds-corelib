/* Test side of fake_port_bound.h: forwards to the port and configuration
 * the test passed to seds_core_init() (a real board binds its own lock,
 * router and UART here instead).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "fake_port_bound.h"

#include <seds/corelib.h>

extern SedsRouter *seds_core__router;

bool fake_bound_lock(void)
{
    const seds_core_port_t *p = seds_core_port();
    return p->router_lock == NULL || p->router_lock(p->ctx);
}

bool fake_bound_unlock(void)
{
    const seds_core_port_t *p = seds_core_port();
    return p->router_unlock == NULL || p->router_unlock(p->ctx);
}

SedsRouter *fake_bound_router_if_made(void) { return seds_core__router; }

SedsRouter *fake_bound_router(void)
{
    const seds_core_config_t *c = seds_core_config();
    if (seds_core__router == NULL && c->router_init != NULL) {
        if (c->router_init(seds_core_port()->ctx) != SEDS_OK) return NULL;
    }
    return seds_core__router;
}

void fake_bound_sink(const char *text, size_t len)
{
    const seds_core_port_t *p = seds_core_port();
    if (p->log_sink != NULL) p->log_sink(p->ctx, text, len);
}

uint32_t fake_bound_log_type(void) { return seds_core_config()->log_error_type; }
