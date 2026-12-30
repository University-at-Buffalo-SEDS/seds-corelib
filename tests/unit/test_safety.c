/* SAFETY and seds_core_init(): declaration checks every result and fails loudly.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

enum { T_ABORT = 0x1001, T_FLIGHT = 0x1002, T_VALVE = 0x1003, T_ACT = 0x1004, T_LOG = 0x1005 };

static void setup(void)
{
    fake_reset();
    fake_port_reset();
    fake_add_type(T_ABORT);
    fake_add_type(T_FLIGHT);
    fake_add_type(T_VALVE);
    fake_add_type(T_ACT);
    fake_add_type(T_LOG);
}

SEDS_CORE_SAFETY_TABLE(k_safety, T_ABORT, T_FLIGHT, T_VALVE, T_ACT);

static seds_core_config_t board_cfg(void)
{
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    cfg.safety = k_safety;
    cfg.log_error_type = T_LOG;
    return cfg;
}

static void test_init_declares_all_four_and_tuning(void)
{
    setup();
    const seds_core_port_t port = fake_port();
    const seds_core_config_t cfg = board_cfg();
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    CHECK(fake_is_urgent(T_ABORT));
    CHECK(fake_is_urgent(T_FLIGHT));
    CHECK(fake_is_urgent(T_VALVE));
    CHECK(fake_is_urgent(T_ACT));
    CHECK(!fake_is_urgent(T_LOG));
    CHECK_EQ(fake_urgent_count(), 4);
    CHECK(seds_core_safety_declared());
    CHECK_EQ(g_fake.tuning.batch_max_delay_ms, 0);
    CHECK(g_fake.tuning.payload_compress_threshold == SIZE_MAX);
    /* every other field kept */
    CHECK_EQ(g_fake.tuning.reliable_retransmit_ms, 400);
    CHECK_EQ(g_fake.tuning.batch_bypass_priority, 200);
    CHECK_EQ(seds_core_last_failure().status, SEDS_CORE_OK);
    CHECK_EQ(g_port_state.sink_len, 0);
}

static void test_unknown_type_declares_nothing(void)
{
    setup();
    seds_core_config_t cfg = board_cfg();
    static const uint32_t ids[] = {T_ABORT, T_FLIGHT, 0x2222 /* not in the schema */, T_ACT};
    cfg.safety = (seds_core_safety_types_t){ids, 4};
    const seds_core_port_t port = fake_port();
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_ERR_UNKNOWN_TYPE);
    CHECK_EQ(fake_urgent_count(), 0);
    CHECK_EQ(g_fake.set_class_calls, 0);
    CHECK(!seds_core_safety_declared());
    CHECK_EQ(g_fake.tuning_set_calls, 0); /* init stopped at the failure */
    const seds_core_failure_t f = seds_core_last_failure();
    CHECK_EQ(f.status, SEDS_CORE_ERR_UNKNOWN_TYPE);
    CHECK_EQ(f.type, 0x2222);
    CHECK(fake_sink_has("seds_core: safety: type not in the schema (-2) type=0x00002222"));
}

static void test_missing_abort_is_an_error(void)
{
    setup();
    const seds_core_port_t port = fake_port();
    CHECK_EQ(seds_core_init(&port, NULL), SEDS_CORE_ERR_ARG); /* no configuration */
    CHECK(fake_sink_has("seds_core: init: no configuration (-1)"));
    seds_core_config_t none = SEDS_CORE_CONFIG_DEFAULT; /* names no ABORT */
    CHECK_EQ(seds_core_init(&port, &none), SEDS_CORE_ERR_ARG);
    CHECK(fake_sink_has("no ABORT type or bad table"));
    static const uint32_t ids[] = {0, T_FLIGHT};
    seds_core_safety_types_t t = {ids, 2};
    CHECK_EQ(seds_core_declare_safety_types(&t), SEDS_CORE_ERR_ARG);
    CHECK_EQ(seds_core_declare_safety_types(NULL), SEDS_CORE_ERR_ARG);
    CHECK_EQ(fake_urgent_count(), 0);
}

static void test_full_table_fails_loudly(void)
{
    setup();
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = board_cfg();
    cfg.declare_safety = false;
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    /* Another part of the firmware filled 6 slots. */
    for (uint32_t i = 0; i < 6; ++i) CHECK(seds_dtype_set_scheduling_class(0x3000 + i, -1));
    CHECK_EQ(seds_core_declare_safety_types(&cfg.safety), SEDS_CORE_ERR_URGENT_FULL);
    CHECK(fake_is_urgent(T_ABORT)); /* declared before the refusal: kept */
    CHECK(fake_is_urgent(T_FLIGHT));
    CHECK(!fake_is_urgent(T_VALVE));
    CHECK(!seds_core_safety_declared());
    CHECK_EQ(seds_core_last_failure().type, T_VALVE);
    CHECK(fake_sink_has("urgent table full (-3) type=0x00001003"));
}

static void test_board_without_some_types_and_extra(void)
{
    setup();
    fake_add_type(0x4444);
    fake_add_type(SEDS_DT_TELEMETRY_ERROR); /* every schema has the built-in type 0 */
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = board_cfg();
    /* SEDS_CORE_SAFETY_NONE (0) = a type this build does not have; a duplicate is declared twice (harmless) */
    static const uint32_t ids[] = {T_ABORT, SEDS_CORE_SAFETY_NONE, 0, T_ACT, 0x4444, T_ABORT};
    cfg.safety = (seds_core_safety_types_t){ids, 6};
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);
    CHECK_EQ(fake_urgent_count(), 3);
    CHECK(fake_is_urgent(0x4444));
    CHECK(!fake_is_urgent(T_FLIGHT));
    /* the skip value is the error string type, which never becomes urgent */
    CHECK_EQ(SEDS_CORE_SAFETY_NONE, (uint32_t)SEDS_DT_TELEMETRY_ERROR);
    CHECK(!fake_is_urgent(SEDS_DT_TELEMETRY_ERROR));
    /* twice is harmless */
    CHECK_EQ(seds_core_declare_safety_types(&cfg.safety), SEDS_CORE_OK);
    CHECK_EQ(fake_urgent_count(), 3);
}

static void test_too_many_types(void)
{
    setup();
    uint32_t ids[9];
    ids[0] = T_ABORT;
    for (uint32_t i = 1; i < 9; ++i) {
        ids[i] = 0x5000 + i;
        fake_add_type(ids[i]);
    }
    seds_core_safety_types_t t = {ids, 9};
    CHECK_EQ(seds_core_declare_safety_types(&t), SEDS_CORE_ERR_ARG);
    CHECK_EQ(g_fake.set_class_calls, 0);
    t.count = 8;
    CHECK_EQ(seds_core_declare_safety_types(&t), SEDS_CORE_OK);
    t.ids = NULL;
    CHECK_EQ(seds_core_declare_safety_types(&t), SEDS_CORE_ERR_ARG);
    t.ids = ids;
    t.count = 0;
    CHECK_EQ(seds_core_declare_safety_types(&t), SEDS_CORE_ERR_ARG);
}

static void test_tuning_failures_reported(void)
{
    setup();
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = board_cfg();
    g_fake.tuning_get_result = SEDS_ERR;
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_ERR_SEDSNET);
    CHECK_EQ(seds_core_last_failure().sedsnet, SEDS_ERR);
    CHECK(fake_sink_has("tuning: refused (-4) sedsnet=-1"));
    g_fake.tuning_get_result = SEDS_OK;
    g_fake.tuning_set_result = SEDS_BAD_ARG;
    CHECK_EQ(seds_core_tuning_no_batch(false), SEDS_CORE_ERR_SEDSNET);
    CHECK(fake_sink_has("tuning: refused (-4) sedsnet=-10"));
    g_fake.tuning_set_result = SEDS_OK;
    CHECK_EQ(seds_core_tuning_no_batch(false), SEDS_CORE_OK);
    CHECK_EQ(g_fake.tuning.payload_compress_threshold, 128); /* not asked */
    CHECK(seds_core_last_failure().count >= 2U);
}

static void test_no_port_still_works(void)
{
    setup();
    const seds_core_config_t cfg = board_cfg();
    CHECK_EQ(seds_core_init(NULL, &cfg), SEDS_CORE_OK);
    CHECK_EQ(fake_urgent_count(), 4);
    static const uint32_t ids[] = {0x9999};
    seds_core_safety_types_t bad = {ids, 1};
    CHECK_EQ(seds_core_declare_safety_types(&bad), SEDS_CORE_ERR_UNKNOWN_TYPE); /* no sink: no crash */
}

int main(void)
{
    test_init_declares_all_four_and_tuning();
    test_unknown_type_declares_nothing();
    test_missing_abort_is_an_error();
    test_full_table_fails_loudly();
    test_board_without_some_types_and_extra();
    test_too_many_types();
    test_tuning_failures_reported();
    test_no_port_still_works();
    TEST_MAIN_END();
}
