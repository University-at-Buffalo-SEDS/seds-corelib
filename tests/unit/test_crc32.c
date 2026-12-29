/* CRC32: software path against a bitwise reference, install, self-test, busy fallback.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

static uint32_t ref_crc(uint32_t crc, const uint8_t *d, size_t n)
{
    crc = ~crc;
    while (n--) {
        crc ^= *d++;
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}

static int g_hw_calls;
static int g_nested_sw;

static uint32_t good_hw(uint32_t crc, const uint8_t *d, size_t n)
{
    ++g_hw_calls;
    return ref_crc(crc, d, n);
}

/* A "hardware" call preempted by another user (as an ISR would): the
 * nested call must not enter hw again. */
static int g_nest;
static uint32_t nesting_hw(uint32_t crc, const uint8_t *d, size_t n)
{
    ++g_hw_calls;
    if (g_nest) {
        g_nest = 0;
        const uint8_t x[3] = {1, 2, 3};
        const int before = g_hw_calls;
        const uint32_t inner = seds_core_crc32(0, x, 3);
        if (g_hw_calls == before && inner == ref_crc(0, x, 3)) ++g_nested_sw;
    }
    return ref_crc(crc, d, n);
}

static uint32_t bad_hw(uint32_t crc, const uint8_t *d, size_t n)
{
    return ref_crc(crc, d, n) ^ (n == 7 ? 1U : 0U); /* wrong for one length only */
}

int main(void)
{
    fake_reset();
    fake_port_reset();
    const seds_core_port_t port = fake_port();
    seds_core_config_t cfg = SEDS_CORE_CONFIG_DEFAULT;
    cfg.declare_safety = false;
    cfg.no_batch = false;
    CHECK_EQ(seds_core_init(&port, &cfg), SEDS_CORE_OK);

    const uint8_t check[] = "123456789";
    CHECK_EQ(seds_core_crc32_sw(0, check, 9), 0xCBF43926U);
    uint8_t buf[300];
    for (size_t i = 0; i < sizeof buf; ++i) buf[i] = (uint8_t)(i * 37U + 11U);
    for (size_t n = 0; n < sizeof buf; n += 13) {
        CHECK_EQ(seds_core_crc32_sw(0x12345678U, buf, n), ref_crc(0x12345678U, buf, n));
    }
    /* incremental */
    CHECK_EQ(seds_core_crc32_sw(seds_core_crc32_sw(0, buf, 100), buf + 100, 200), ref_crc(0, buf, 300));

    /* before install: software, no SEDSnet hook */
    CHECK_EQ(seds_core_crc32_state(), 0);
    CHECK_EQ(seds_core_crc32(0, check, 9), 0xCBF43926U);
    CHECK(g_fake.crc_fn == NULL);

    /* a unit that fails its self-test is never installed */
    CHECK_EQ(seds_core_crc32_install(bad_hw), SEDS_CORE_ERR_ARG);
    CHECK_EQ(seds_core_crc32_state(), 2);
    CHECK(g_fake.crc_fn == NULL);
    CHECK_EQ(seds_core_last_failure().status, SEDS_CORE_OK); /* state 2 says it; not a failure report */
    CHECK_EQ(seds_core_crc32_install(NULL), SEDS_CORE_ERR_ARG);
    CHECK(fake_sink_has("crc32: no hardware function"));

    CHECK_EQ(seds_core_crc32_install(good_hw), SEDS_CORE_OK);
    CHECK_EQ(seds_core_crc32_state(), 1);
    CHECK(g_fake.crc_fn == seds_core_crc32);
    g_hw_calls = 0;
    CHECK_EQ(seds_core_crc32(0, buf, 300), ref_crc(0, buf, 300));
    CHECK_EQ(g_hw_calls, 1);
    CHECK_EQ(seds_core_crc32(77U, buf, 0), 77U); /* len 0: unchanged, no hw call */
    CHECK_EQ(g_hw_calls, 1);

    CHECK_EQ(seds_core_crc32_install(nesting_hw), SEDS_CORE_OK);
    g_nest = 1;
    g_nested_sw = 0;
    CHECK_EQ(seds_core_crc32(0, buf, 50), ref_crc(0, buf, 50));
    CHECK_EQ(g_nested_sw, 1);
    /* lock released afterwards */
    g_hw_calls = 0;
    (void)seds_core_crc32(0, buf, 5);
    CHECK_EQ(g_hw_calls, 1);
    TEST_MAIN_END();
}
