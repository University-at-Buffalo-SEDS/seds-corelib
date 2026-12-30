/* SEDS CoreLib: port and configuration storage, init, failure reports.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "seds/core/port.h"
#include "seds/core/safety.h"

#include <string.h>

#include "internal.h"

seds_core_port_t seds_core__port;
seds_core_config_t seds_core__cfg; /* zero (.bss) until seds_core_init() */
SedsRouter *seds_core__router;

const seds_core_port_t *seds_core_port(void) { return &seds_core__port; }
const seds_core_config_t *seds_core_config(void) { return &seds_core__cfg; }

void seds_core__sink(const char *text, size_t len)
{
    if (seds_core__port.log_sink != NULL && text != NULL && len != 0U) {
        seds_core__port.log_sink(seds_core__port.ctx, text, len);
    }
}

#if SEDS_CORE_FAIL_REPORT
static seds_core_failure_t s_failure;

static size_t put_text(char *dst, size_t at, size_t cap, const char *s)
{
    while (*s != '\0' && at < cap) dst[at++] = *s++;
    return at;
}

static size_t put_hex32(char *dst, size_t at, size_t cap, uint32_t v)
{
    static const char k_hex[] = "0123456789ABCDEF";
    at = put_text(dst, at, cap, "0x");
    for (int shift = 28; shift >= 0 && at < cap; shift -= 4) dst[at++] = k_hex[(v >> shift) & 0xFU];
    return at;
}

static size_t put_int(char *dst, size_t at, size_t cap, int32_t v)
{
    char tmp[12];
    size_t n = 0U;
    uint32_t mag = v < 0 ? 0U - (uint32_t)v : (uint32_t)v;
    if (v < 0 && at < cap) dst[at++] = '-';
    do {
        tmp[n++] = (char)('0' + (mag % 10U));
        mag /= 10U;
    } while (mag != 0U);
    while (n != 0U && at < cap) dst[at++] = tmp[--n];
    return at;
}

seds_core_status_t seds_core__fail(seds_core_status_t status, const char *what, uint32_t type,
                                   int32_t sedsnet)
{
    uint32_t saved = 0U;
    const bool crit = seds_core__port.crit_enter != NULL && seds_core__port.crit_exit != NULL;
    if (crit) saved = seds_core__port.crit_enter(seds_core__port.ctx);
    s_failure.status = status;
    s_failure.type = type;
    s_failure.sedsnet = sedsnet;
    if (s_failure.count != UINT32_MAX) ++s_failure.count;
    if (crit) seds_core__port.crit_exit(seds_core__port.ctx, saved);

    if (seds_core__port.log_sink != NULL) {
        /* "seds_core: <what> (<status>) type=0x........ sedsnet=<n>" */
        char line[112];
        size_t at = put_text(line, 0U, sizeof line, "seds_core: ");
        at = put_text(line, at, sizeof line, what);
        at = put_text(line, at, sizeof line, " (");
        at = put_int(line, at, sizeof line, (int32_t)status);
        at = put_text(line, at, sizeof line, ")");
        if (type != 0U) {
            at = put_text(line, at, sizeof line, " type=");
            at = put_hex32(line, at, sizeof line, type);
        }
        if (sedsnet != 0) {
            at = put_text(line, at, sizeof line, " sedsnet=");
            at = put_int(line, at, sizeof line, sedsnet);
        }
        at = put_text(line, at, sizeof line, "\r\n");
        seds_core__sink(line, at);
    }
    return status;
}

seds_core_failure_t seds_core_last_failure(void)
{
    seds_core_failure_t copy;
    uint32_t saved = 0U;
    const bool crit = seds_core__port.crit_enter != NULL && seds_core__port.crit_exit != NULL;
    if (crit) saved = seds_core__port.crit_enter(seds_core__port.ctx);
    copy = s_failure;
    if (crit) seds_core__port.crit_exit(seds_core__port.ctx, saved);
    return copy;
}
#endif /* SEDS_CORE_FAIL_REPORT */

seds_core_status_t seds_core_init(const seds_core_port_t *port, const seds_core_config_t *cfg)
{
    if (port != NULL) {
        seds_core__port = *port;
    } else {
        memset(&seds_core__port, 0, sizeof seds_core__port);
    }
#if SEDS_CORE_FAIL_REPORT
    seds_core__report = seds_core__fail;
#endif
    if (cfg == NULL) {
        memset(&seds_core__cfg, 0, sizeof seds_core__cfg);
        return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "init: no configuration", 0U, 0);
    }
    seds_core__cfg = *cfg;

    seds_core_status_t st = SEDS_CORE_OK;
    if (seds_core__cfg.declare_safety) {
        st = seds_core_declare_safety_types(&seds_core__cfg.safety);
        if (st != SEDS_CORE_OK) return st;
    }
    if (seds_core__cfg.no_batch) {
        st = seds_core_tuning_no_batch(seds_core__cfg.no_compress);
    }
    return st;
}

void seds_core_set_router(SedsRouter *router) { seds_core__router = router; }

#ifdef SEDS_CORE_PORT_HEADER
/* Bound at build time: the board's router and lock. */
SedsRouter *seds_core_router(void) { return SEDS_CORE__ROUTER_IF_MADE(); }
bool seds_core_router_enter(void) { return SEDS_CORE__ENTER(); }
bool seds_core_router_leave(void) { return SEDS_CORE__LEAVE(); }
#else
SedsRouter *seds_core_router(void) { return seds_core__router; }

bool seds_core_router_enter(void)
{
    return seds_core__port.router_lock == NULL || seds_core__port.router_lock(seds_core__port.ctx);
}

bool seds_core_router_leave(void)
{
    return seds_core__port.router_unlock == NULL || seds_core__port.router_unlock(seds_core__port.ctx);
}
#endif

uint64_t seds_core_now_ms(void)
{
    return seds_core__port.now_ms != NULL ? seds_core__port.now_ms(seds_core__port.ctx) : 0U;
}

SedsRouter *seds_core__ensure_router(void)
{
    if (seds_core__router == NULL && seds_core__cfg.router_init != NULL) {
        if (seds_core__cfg.router_init(seds_core__port.ctx) != SEDS_OK) return NULL;
    }
    return seds_core__router;
}
