/* LOG: the length sent is the length kept (no over-read past 512 bytes).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

/* The real error string type: SEDSnet's built-in TELEMETRY_ERROR is type 0. */
enum { T_ABORT = 0x1001, T_LOG = SEDS_DT_TELEMETRY_ERROR, T_OTHER = 0x1005 };
static SedsRouter *const k_router = (SedsRouter *)(uintptr_t)0x1000;

static void setup(bool with_router)
{
    fake_reset();
    fake_port_reset();
    fake_add_type(T_ABORT);
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    static const uint32_t ids[] = {T_ABORT};
    cfg.safety = (seds_core_safety_types_t){ids, 1};
    cfg.router_init = fake_router_init;
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    seds_core_set_router(with_router ? k_router : NULL);
}

static void test_short_message(void)
{
    setup(true);
    CHECK_EQ(seds_core_log_error(true, "valve %d %s", 3, "stuck"), SEDS_OK);
    CHECK_EQ(g_fake.log_calls, 1);
    CHECK_EQ(g_fake.log_type, T_LOG);
    CHECK_EQ(g_fake.log_len, strlen("valve 3 stuck"));
    CHECK(memcmp(g_fake.log_bytes, "valve 3 stuck", g_fake.log_len) == 0);
    CHECK_EQ(g_fake.log_queue, 1);
    CHECK(g_fake.log_router == k_router);
    CHECK_EQ(g_port_state.lock_depth, 0);
    CHECK_EQ(g_port_state.lock_calls, 1);
    CHECK_EQ(seds_core_log_error(false, "x"), SEDS_OK);
    CHECK_EQ(g_fake.log_queue, 0);
}

/* 0.1.0 refused type 0 as "not configured" and dropped every error string:
 * SEDS_DT_TELEMETRY_ERROR is 0. The defaults (and FROM_SCHEMA) use it. */
static void test_type_zero_sends(void)
{
    setup(true);
    CHECK_EQ(seds_core_config()->log_error_type, 0U);
    CHECK_EQ(seds_core_log_error(false, "e%d", 0), SEDS_OK);
    CHECK_EQ(g_fake.log_calls, 1);
    CHECK_EQ(g_fake.log_type, 0U);
    CHECK_EQ(g_fake.log_len, 2U);
    CHECK(memcmp(g_fake.log_bytes, "e0", 2U) == 0);

    /* another type is sent as given */
    fake_reset();
    fake_add_type(T_ABORT);
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    static const uint32_t ids[] = {T_ABORT};
    cfg.safety = (seds_core_safety_types_t){ids, 1};
    cfg.log_error_type = T_OTHER;
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    seds_core_set_router(k_router);
    CHECK_EQ(seds_core_log_error(false, "x"), SEDS_OK);
    CHECK_EQ(g_fake.log_type, T_OTHER);
}

static void test_long_message_is_cut_and_length_clamped(void)
{
    setup(true);
    static char big[2000];
    memset(big, 'A', sizeof big - 1);
    big[sizeof big - 1] = '\0';
    big[SEDS_CORE_LOG_MAX - 1] = 'Z'; /* the last byte kept */
    CHECK_EQ(seds_core_log_error(true, "%s", big), SEDS_OK);
    CHECK_EQ(g_fake.log_len, SEDS_CORE_LOG_MAX); /* the old bug sent 1999 bytes */
    CHECK_EQ(g_fake.log_bytes[SEDS_CORE_LOG_MAX - 1], 'Z');
    /* exactly the limit, and one byte under */
    big[SEDS_CORE_LOG_MAX] = '\0';
    CHECK_EQ(seds_core_log_error(true, "%s", big), SEDS_OK);
    CHECK_EQ(g_fake.log_len, SEDS_CORE_LOG_MAX);
    big[SEDS_CORE_LOG_MAX - 1] = '\0';
    CHECK_EQ(seds_core_log_error(true, "%s", big), SEDS_OK);
    CHECK_EQ(g_fake.log_len, SEDS_CORE_LOG_MAX - 1);
}

static void test_errors(void)
{
    setup(true);
    CHECK_EQ(seds_core_log_error(true, NULL), SEDS_BAD_ARG);
    CHECK_EQ(g_port_state.lock_depth, 0);
    g_port_state.refuse_lock = true;
    CHECK_EQ(seds_core_log_error(true, "x"), SEDS_BAD_ARG);
    g_port_state.refuse_lock = false;
    g_port_state.refuse_unlock = true;
    CHECK_EQ(seds_core_log_error(true, "x"), SEDS_ERR);
    g_port_state.refuse_unlock = false;
    g_port_state.lock_depth = 0;
    g_fake.log_result = SEDS_PERMISSION_DENIED;
    CHECK_EQ(seds_core_log_error(true, "x"), SEDS_PERMISSION_DENIED);

    /* no router: the board's router_init runs */
    setup(false);
    g_port_state.router_init_result = SEDS_ERR;
    CHECK_EQ(seds_core_log_error(true, "x"), SEDS_ERR);
    CHECK_EQ(g_port_state.router_init_calls, 1);
    CHECK_EQ(g_fake.log_calls, 0);
    g_port_state.router_init_result = SEDS_OK;
    g_fake_router_to_make = k_router;
    CHECK_EQ(seds_core_log_error(true, "y"), SEDS_OK);
    CHECK(seds_core_router() == k_router);
    CHECK_EQ(g_fake.log_calls, 1);

#ifndef SEDS_CORE_PORT_HEADER
    /* LOG switched off (the bound build has no switch: the board's header
     * names the type) */
    fake_reset();
    fake_add_type(T_ABORT);
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    static const uint32_t ids[] = {T_ABORT};
    cfg.safety = (seds_core_safety_types_t){ids, 1};
    cfg.log_enabled = false;
    const seds_core_port_t port = fake_port();
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    seds_core_set_router(k_router);
    CHECK_EQ(seds_core_log_error(true, "x"), SEDS_BAD_ARG);
    CHECK_EQ(g_fake.log_calls, 0);

    /* an all-zero configuration (as before seds_core_init()) sends nothing,
     * though its log_error_type 0 is a valid type */
    const seds_core_config_t zero = {0};
    CHECK_EQ(zero.log_enabled, false);
    cfg = zero;
    cfg.safety = (seds_core_safety_types_t){ids, 1};
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    seds_core_set_router(k_router);
    CHECK_EQ(seds_core_log_error(true, "x"), SEDS_BAD_ARG);
    CHECK_EQ(g_fake.log_calls, 0);
#endif
}

static void test_print_error(void)
{
    setup(true);
    CHECK_EQ(seds_core_print_error(-10), SEDS_OK);
    CHECK(fake_sink_has("Error: fake error -10\r\n"));
}

int main(void)
{
    test_short_message();
    test_type_zero_sends();
    test_long_message_is_cut_and_length_clamped();
    test_errors();
    test_print_error();
    TEST_MAIN_END();
}
