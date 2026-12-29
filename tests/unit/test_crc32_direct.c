/* CRC32 direct-call build: the board's function bound by name.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

extern int g_fake_crc_mode, g_fake_crc_calls, g_fake_crc_setups;
uint32_t fake_crc32_hw(uint32_t crc, const uint8_t *data, size_t len);

static uint32_t other_hw(uint32_t crc, const uint8_t *data, size_t len)
{
    return fake_crc32_hw(crc, data, len);
}

int main(void)
{
#ifndef SEDS_CORE_CRC32_DIRECT_TEST
    fprintf(stderr, "built without the direct-call option\n");
    return 1;
#else
    fake_reset();
    fake_port_reset();
    const uint8_t check[] = "123456789";
    g_fake_crc_calls = 0;
    CHECK_EQ(seds_core_crc32(0, check, 9), 0xCBF43926U); /* not installed: software */
    CHECK_EQ(g_fake_crc_calls, 0);
    g_fake_crc_mode = 1;
    CHECK_EQ(seds_core_crc32_install(NULL), SEDS_CORE_ERR_ARG); /* fails its self-test */
    CHECK_EQ(seds_core_crc32_state(), 2);
    CHECK(g_fake.crc_fn == NULL);
#ifdef SEDS_CORE_CRC32_HW_HEADER
    CHECK_EQ(g_fake_crc_setups, 1); /* the header's set-up ran before the self-test */
#else
    CHECK_EQ(g_fake_crc_setups, 0);
#endif
    g_fake_crc_calls = 0;
    CHECK_EQ(seds_core_crc32(0, check, 9), 0xCBF43926U);
    CHECK_EQ(g_fake_crc_calls, 0);
    g_fake_crc_mode = 0;
    CHECK_EQ(seds_core_crc32_install(other_hw), SEDS_CORE_OK); /* the argument is ignored */
    CHECK_EQ(seds_core_crc32_install(fake_crc32_hw), SEDS_CORE_OK);
    CHECK_EQ(seds_core_crc32_state(), 1);
    CHECK(g_fake.crc_fn == seds_core_crc32);
    g_fake_crc_calls = 0;
    CHECK_EQ(seds_core_crc32(0, check, 9), 0xCBF43926U);
    CHECK_EQ(g_fake_crc_calls, 1);
    TEST_MAIN_END();
#endif
}
