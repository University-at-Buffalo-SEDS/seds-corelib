/* Fake port for the unit tests.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

int g_failures;
fake_port_t g_port_state;
SedsRouter *g_fake_router_to_make;

static uint64_t p_now_ms(void *ctx)
{
    (void)ctx;
    return g_port_state.now_ms;
}

static bool p_lock(void *ctx)
{
    (void)ctx;
    ++g_port_state.lock_calls;
    if (g_port_state.refuse_lock) return false;
    ++g_port_state.lock_depth;
    return true;
}

static bool p_unlock(void *ctx)
{
    (void)ctx;
    ++g_port_state.unlock_calls;
    if (g_port_state.lock_depth <= 0) {
        fprintf(stderr, "fake port: unlock without lock\n");
        ++g_failures;
    }
    --g_port_state.lock_depth;
    return !g_port_state.refuse_unlock;
}

static uint32_t p_crit_enter(void *ctx)
{
    (void)ctx;
    return (uint32_t)g_port_state.crit_depth++;
}

static void p_crit_exit(void *ctx, uint32_t saved)
{
    (void)ctx;
    --g_port_state.crit_depth;
    if ((uint32_t)g_port_state.crit_depth != saved) {
        fprintf(stderr, "fake port: unbalanced critical section\n");
        ++g_failures;
    }
}

static int p_get(void *ctx, uint32_t key, void *buf, size_t *len)
{
    (void)ctx;
    if (g_port_state.persist_fail_get) return -5;
    for (int i = 0; i < 8; ++i) {
        if (g_port_state.kv[i].present && g_port_state.kv[i].key == key) {
            const size_t n = g_port_state.kv[i].len < *len ? g_port_state.kv[i].len : *len;
            memcpy(buf, g_port_state.kv[i].data, n);
            *len = g_port_state.kv[i].len;
            return SEDS_CORE_PERSIST_FOUND;
        }
    }
    return SEDS_CORE_PERSIST_ABSENT;
}

static int p_set(void *ctx, uint32_t key, const void *buf, size_t len)
{
    (void)ctx;
    ++g_port_state.set_calls;
    if (g_port_state.persist_fail_set) return -5;
    if (len > sizeof g_port_state.kv[0].data) return -6;
    int slot = -1;
    for (int i = 0; i < 8; ++i) {
        if (g_port_state.kv[i].present && g_port_state.kv[i].key == key) slot = i;
    }
    for (int i = 0; i < 8 && slot < 0; ++i) {
        if (!g_port_state.kv[i].present) slot = i;
    }
    if (slot < 0) return -7;
    g_port_state.kv[slot].present = true;
    g_port_state.kv[slot].key = key;
    memcpy(g_port_state.kv[slot].data, buf, len);
    g_port_state.kv[slot].len = len;
    return 0;
}

static void p_sink(void *ctx, const char *text, size_t len)
{
    (void)ctx;
    const size_t room = sizeof g_port_state.sink - 1U - g_port_state.sink_len;
    const size_t n = len < room ? len : room;
    memcpy(g_port_state.sink + g_port_state.sink_len, text, n);
    g_port_state.sink_len += n;
    g_port_state.sink[g_port_state.sink_len] = '\0';
}

seds_core_port_t fake_port(void)
{
    seds_core_port_t p;
    memset(&p, 0, sizeof p);
    p.ctx = &g_port_state;
    p.now_ms = p_now_ms;
    p.router_lock = p_lock;
    p.router_unlock = p_unlock;
    p.crit_enter = p_crit_enter;
    p.crit_exit = p_crit_exit;
    p.persist_get = p_get;
    p.persist_set = p_set;
    p.log_sink = p_sink;
    return p;
}

void fake_port_reset(void)
{
    memset(&g_port_state, 0, sizeof g_port_state);
    g_fake_router_to_make = NULL;
}

bool fake_sink_has(const char *needle) { return strstr(g_port_state.sink, needle) != NULL; }

SedsResult fake_router_init(void *ctx)
{
    (void)ctx;
    ++g_port_state.router_init_calls;
    if (g_port_state.router_init_result != SEDS_OK) return g_port_state.router_init_result;
    seds_core_set_router(g_fake_router_to_make);
    return SEDS_OK;
}

/* The "hardware" CRC for the direct-call build (SEDS_CORE_CRC32_HW=fake_crc32_hw). */
int g_fake_crc_mode;
int g_fake_crc_calls;
int g_fake_crc_setups;
void fake_crc32_setup(void);
void fake_crc32_setup(void) { ++g_fake_crc_setups; }
static uint32_t ref_crc32(uint32_t crc, const uint8_t *d, size_t n)
{
    crc = ~crc;
    while (n--) {
        crc ^= *d++;
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}
uint32_t fake_crc32_hw(uint32_t crc, const uint8_t *data, size_t len);
uint32_t fake_crc32_hw(uint32_t crc, const uint8_t *data, size_t len)
{
    ++g_fake_crc_calls;
    return ref_crc32(crc, data, len) ^ ((g_fake_crc_mode == 1 && len == 7U) ? 1U : 0U);
}
