/* SAFETY without seds_core_init(): status and failed type only, no port.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

int main(void)
{
    fake_reset();
    fake_port_reset();
    fake_add_type(11);
    fake_add_type(12);
    uint32_t ids[] = {11, 12, 13, 0};
    seds_core_safety_types_t t = {ids, 4};
    CHECK_EQ(seds_core_declare_safety_types(&t), SEDS_CORE_ERR_UNKNOWN_TYPE);
    CHECK_EQ(seds_core_safety_failed_type(), 13);
    CHECK_EQ(fake_urgent_count(), 0);
#if !defined(SEDS_CORE_FAIL_REPORT) || SEDS_CORE_FAIL_REPORT
    CHECK_EQ(seds_core_last_failure().status, SEDS_CORE_OK); /* the core never saw it */
#endif
    CHECK_EQ(seds_core_declare_safety_types(NULL), SEDS_CORE_ERR_ARG);
    ids[2] = 0;
    CHECK_EQ(seds_core_declare_safety_types(&t), SEDS_CORE_OK);
    CHECK(seds_core_safety_declared());
    CHECK(fake_is_urgent(11) && fake_is_urgent(12));
    g_fake.tuning_set_result = SEDS_BAD_ARG;
    CHECK_EQ(seds_core_tuning_no_batch(true), SEDS_CORE_ERR_SEDSNET);
    g_fake.tuning_set_result = SEDS_OK;
    CHECK_EQ(seds_core_tuning_no_batch(true), SEDS_CORE_OK);
    CHECK_EQ(g_fake.tuning.batch_max_delay_ms, 0);
    CHECK_EQ(g_port_state.sink_len, 0);
    TEST_MAIN_END();
}
