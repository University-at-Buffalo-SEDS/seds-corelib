/* Minimal test helpers and a fake port (unit tests only).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDS_CORE_TEST_CHECK_H
#define SEDS_CORE_TEST_CHECK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <seds/corelib.h>

#include "sedsnet_fake.h"

extern int g_failures;

#define CHECK(cond_)                                                                \
    do {                                                                            \
        if (!(cond_)) {                                                             \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond_); \
            ++g_failures;                                                           \
        }                                                                           \
    } while (0)

#define CHECK_EQ(a_, b_)                                                                         \
    do {                                                                                         \
        const long long va_ = (long long)(a_), vb_ = (long long)(b_);                            \
        if (va_ != vb_) {                                                                        \
            fprintf(stderr, "%s:%d: CHECK_EQ failed: %s (%lld) != %s (%lld)\n", __FILE__, __LINE__, \
                    #a_, va_, #b_, vb_);                                                         \
            ++g_failures;                                                                        \
        }                                                                                        \
    } while (0)

#define TEST_MAIN_END()                                       \
    do {                                                      \
        if (g_failures != 0) {                                \
            fprintf(stderr, "%d check(s) failed\n", g_failures); \
            return 1;                                         \
        }                                                     \
        printf("ok\n");                                       \
        return 0;                                             \
    } while (0)

/* ---- fake port ---- */
typedef struct {
    int lock_depth, lock_calls, unlock_calls;
    bool refuse_lock, refuse_unlock;
    int crit_depth;
    uint64_t now_ms;
    char sink[4096];
    size_t sink_len;
    /* persist: a few keys */
    struct {
        uint32_t key;
        bool present;
        uint8_t data[512];
        size_t len;
    } kv[8];
    int persist_fail_get, persist_fail_set;
    int set_calls;
    int router_init_calls;
    SedsResult router_init_result;
} fake_port_t;

extern fake_port_t g_port_state;
seds_core_port_t fake_port(void);
void fake_port_reset(void);
bool fake_sink_has(const char *needle);
/* A board's router_init: sets this router. */
extern SedsRouter *g_fake_router_to_make;
SedsResult fake_router_init(void *ctx);

#endif
