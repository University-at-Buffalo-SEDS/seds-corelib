/* ROUTER: locked wrappers, pumps, time sync settings and local Unix time.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

enum { T_ABORT = 0x1001, T_DATA = 0x2001 };
static SedsRouter *const k_router = (SedsRouter *)(uintptr_t)0x2000;

static void setup(int32_t master_priority)
{
    fake_reset();
    fake_port_reset();
    fake_add_type(T_ABORT);
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    static const uint32_t ids[] = {T_ABORT};
    cfg.safety = (seds_core_safety_types_t){ids, 1};
    cfg.timesync.master_priority = master_priority;
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    seds_core_set_router(k_router);
}

static void test_wrappers(void)
{
    setup(-1);
    const float f[3] = {1.0f, 2.0f, 3.0f};
    CHECK_EQ(seds_core_log_typed(T_DATA, f, 3, sizeof f[0], false), SEDS_OK);
    CHECK_EQ(g_fake.log_kind, SEDS_EK_FLOAT);
    CHECK_EQ(g_fake.log_len, 12);
    CHECK_EQ(g_fake.log_queue, 0);
    const uint16_t u[2] = {1, 2};
    CHECK_EQ(seds_core_log_typed(T_DATA, u, 2, sizeof u[0], true), SEDS_OK);
    CHECK_EQ(g_fake.log_kind, SEDS_EK_UNSIGNED);
    CHECK_EQ(g_fake.log_queue, 1);
    CHECK_EQ(seds_core_log_typed(T_DATA, NULL, 2, 2, false), SEDS_BAD_ARG);
    CHECK_EQ(seds_core_log_typed(T_DATA, u, 0, 2, false), SEDS_BAD_ARG);
    CHECK_EQ(seds_core_log_string(T_DATA, "hello", false), SEDS_OK);
    CHECK_EQ(g_fake.log_len, 5);
    CHECK_EQ(seds_core_log_string(T_DATA, NULL, false), SEDS_BAD_ARG);
    CHECK_EQ(seds_core_dispatch_tx(), SEDS_OK);
    CHECK_EQ(seds_core_process_rx(), SEDS_OK);
    CHECK_EQ(seds_core_dispatch_tx_timeout(7), SEDS_OK);
    CHECK_EQ(g_fake.last_timeout, 7);
    CHECK_EQ(seds_core_process_rx_timeout(9), SEDS_OK);
    CHECK_EQ(g_fake.last_timeout, 9);
    CHECK_EQ(g_fake.tx_calls + g_fake.rx_calls + g_fake.tx_timeout_calls + g_fake.rx_timeout_calls, 4);
    CHECK_EQ(g_port_state.lock_depth, 0);
    CHECK_EQ(g_port_state.lock_calls, g_port_state.unlock_calls);

    g_port_state.refuse_lock = true;
    CHECK_EQ(seds_core_dispatch_tx(), SEDS_BAD_ARG);
    CHECK_EQ(g_fake.tx_calls, 1);
    g_port_state.refuse_lock = false;
    g_port_state.refuse_unlock = true;
    CHECK_EQ(seds_core_process_rx(), SEDS_ERR);
    g_port_state.refuse_unlock = false;
    seds_core_set_router(NULL); /* no router_init configured */
    g_port_state.lock_depth = 0;
    CHECK_EQ(seds_core_dispatch_tx(), SEDS_ERR);
}

static void test_utc(void)
{
    seds_core_utc_t t;
    CHECK(seds_core_unix_ms_to_utc(0, &t));
    CHECK(t.year == 1970 && t.month == 1 && t.day == 1 && t.hour == 0);
    CHECK(seds_core_unix_ms_to_utc(951782400000ULL + 12345ULL, &t)); /* 2000-02-29 00:00:12.345 */
    CHECK(t.year == 2000 && t.month == 2 && t.day == 29 && t.second == 12 && t.millisecond == 345);
    CHECK(seds_core_unix_ms_to_utc(1767225599999ULL, &t)); /* 2025-12-31 23:59:59.999 */
    CHECK(t.year == 2025 && t.month == 12 && t.day == 31 && t.hour == 23 && t.minute == 59 && t.second == 59 &&
          t.millisecond == 999);
    CHECK(seds_core_unix_ms_to_utc(1798675200000ULL, &t)); /* 2026-12-31 (day 365 of 2026) */
    CHECK(t.year == 2026 && t.month == 12 && t.day == 31);
    CHECK(seds_core_unix_ms_to_utc(1830297599000ULL, &t)); /* 2027-12-31 23:59:59 */
    CHECK(t.year == 2027 && t.month == 12 && t.day == 31);
    CHECK(seds_core_unix_ms_to_utc(1835481600000ULL, &t)); /* 2028-03-01 (leap year) */
    CHECK(t.year == 2028 && t.month == 3 && t.day == 1);
    CHECK(seds_core_unix_ms_to_utc(1835395200000ULL, &t)); /* 2028-02-29 */
    CHECK(t.year == 2028 && t.month == 2 && t.day == 29);
    CHECK(seds_core_unix_ms_to_utc(1835395199000ULL, &t)); /* 2028-02-28 23:59:59 */
    CHECK(t.year == 2028 && t.month == 2 && t.day == 28);
    CHECK(seds_core_unix_ms_to_utc(1772236800000ULL, &t)); /* 2026-02-28 */
    CHECK(t.year == 2026 && t.month == 2 && t.day == 28);
    CHECK(seds_core_unix_ms_to_utc(1772323200000ULL, &t)); /* 2026-03-01 */
    CHECK(t.year == 2026 && t.month == 3 && t.day == 1);
    CHECK(seds_core_unix_ms_to_utc(1861833600000ULL, &t)); /* 2028-12-31 */
    CHECK(t.year == 2028 && t.month == 12 && t.day == 31);
    CHECK(!seds_core_unix_ms_to_utc(0, NULL));
}

static void test_timesync_consumer(void)
{
#if defined(SEDS_CORE_TIMESYNC_ROLE) && SEDS_CORE_TIMESYNC_ROLE == 2
    /* Built as a fixed source: the configuration cannot make it a consumer. */
    setup(-1);
    CHECK_EQ(seds_core_configure_timesync_locked(k_router), SEDS_OK);
    CHECK_EQ(g_fake.ts_role, 1);
    return;
#endif
    setup(-1);
    CHECK_EQ(seds_core_configure_timesync_locked(k_router), SEDS_OK);
    CHECK_EQ(g_fake.ts_role, 0);
    CHECK_EQ(g_fake.ts_priority, 100);
    CHECK_EQ(g_fake.ts_timeout, 5000);
    CHECK_EQ(g_fake.ts_announce, 2000);
    CHECK_EQ(g_fake.ts_request, 2000);
    CHECK_EQ(seds_core_configure_timesync_locked(NULL), SEDS_BAD_ARG);
    /* a consumer never hands a local time to the router */
    seds_core_set_unix_time_ms(1767225599999ULL);
    CHECK_EQ(g_fake.datetime_calls, 0);
    CHECK_EQ(seds_core_unix_ms(), 0); /* no network time, not a source */
    g_fake.net_time_valid = true;
    g_fake.net_time_ms = 1767000000123ULL;
    CHECK(seds_core_unix_ms() == 1767000000123ULL);
}

static void test_timesync_source(void)
{
#if defined(SEDS_CORE_TIMESYNC_ROLE) && SEDS_CORE_TIMESYNC_ROLE == 1
    /* Built as a fixed consumer: a source configuration changes nothing. */
    setup(1);
    seds_core_set_unix_time_ms(1767225599999ULL);
    CHECK_EQ(seds_core_unix_ms(), 0);
    CHECK_EQ(seds_core_configure_timesync_locked(k_router), SEDS_OK);
    CHECK_EQ(g_fake.ts_role, 0);
    CHECK_EQ(g_fake.ts_priority, 100);
    CHECK_EQ(g_fake.datetime_calls, 0);
    CHECK_EQ(g_port_state.lock_depth, 0);
    return;
#endif
    setup(1);
    seds_core_set_router(NULL);
    seds_core_set_unix_time_ms(1767225599999ULL); /* before the router: kept */
    CHECK_EQ(g_fake.datetime_calls, 0);
    CHECK(seds_core_unix_ms() == 1767225599999ULL);
    CHECK_EQ(seds_core_configure_timesync_locked(k_router), SEDS_OK);
    CHECK_EQ(g_fake.ts_role, 1);
    CHECK_EQ(g_fake.ts_priority, 1);
    CHECK_EQ(g_fake.datetime_calls, 1);
    CHECK(g_fake.dt_year == 2025 && g_fake.dt_month == 12 && g_fake.dt_day == 31 && g_fake.dt_ms == 999);
    seds_core_set_router(k_router);
    seds_core_set_unix_time_ms(951782400000ULL);
    CHECK_EQ(g_fake.datetime_calls, 2);
    CHECK(g_fake.dt_year == 2000 && g_fake.dt_month == 2 && g_fake.dt_day == 29);
    seds_core_set_unix_time_ms(0); /* cleared */
    CHECK_EQ(g_fake.datetime_calls, 2);
    CHECK_EQ(seds_core_unix_ms(), 0);
    CHECK_EQ(g_port_state.lock_depth, 0);
}

int main(void)
{
    test_wrappers();
    test_utc();
    test_timesync_consumer();
    test_timesync_source();
    TEST_MAIN_END();
}
