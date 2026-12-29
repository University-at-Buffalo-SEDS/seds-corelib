/* STAMP and HEALTH (header-only modules).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "check.h"

typedef struct {
    uint16_t time_epoch;
    uint64_t timestamp;
} view_t;

static void test_stamp(void)
{
    CHECK(seds_core_stamp_key(0, 0) == 0U);
    CHECK(seds_core_stamp_key(7, 0) == 0U);                              /* zero stamp: none */
    CHECK(seds_core_stamp_key(1, SEDS_CORE_STAMP_MS_MASK + 1U) == 0U);   /* out of range: 0, not UINT64_MAX */
    CHECK(seds_core_stamp_key(1, SEDS_CORE_STAMP_MS_MASK) != 0U);
    const uint64_t k = seds_core_stamp_key(3, 1767000000000ULL);
    CHECK_EQ(seds_core_stamp_epoch(k), 3);
    CHECK(seds_core_stamp_ms(k) == 1767000000000ULL);
    CHECK(k == ((UINT64_C(3) << 48) | 1767000000000ULL));
    /* order: epoch first, then ms (seds_stamp_cmp order) */
    CHECK(seds_core_stamp_key(2, 5) > seds_core_stamp_key(1, SEDS_CORE_STAMP_MS_MASK));
    CHECK(seds_core_stamp_key(1, 6) > seds_core_stamp_key(1, 5));
    /* a plain-ms mark from before epochs reads as epoch 0 */
    CHECK_EQ(seds_core_stamp_epoch(1767000000000ULL), 0);
    const view_t v = {9, 1234};
    const view_t *pv = &v;
    CHECK(SEDS_CORE_STAMP_OF(pv) == ((UINT64_C(9) << 48) | 1234U));
    /* the old ValveBoard26 47-bit layout */
    const uint64_t vb = (UINT64_C(5) << 47) | 1767000000000ULL;
    CHECK(seds_core_stamp_from_vb47(vb) == seds_core_stamp_key(5, 1767000000000ULL));
    CHECK(seds_core_stamp_from_vb47(0) == 0U);
    CHECK(seds_core_stamp_from_vb47(UINT64_MAX) == 0U);
    CHECK(seds_core_stamp_from_vb47(UINT64_C(1) << 63) == 0U);
    CHECK(seds_core_stamp_from_vb47(1767000000000ULL) == 1767000000000ULL); /* epoch 0 */
}

static void test_health(void)
{
    uint32_t w[SEDS_CORE_HEALTH_WORDS];
    memset(w, 0xA5, sizeof w);
    seds_core_health_begin(w, 0x0000000500000007ULL, 1000U);
    const uint32_t boards[5] = {1U, 2U, 7U, 5U, 1000U}; /* {1U, 2U, uptime, uptime >> 32, HZ} on all 7 */
    for (int i = 0; i < 5; ++i) CHECK_EQ(w[i], boards[i]);
    for (unsigned i = 5; i < SEDS_CORE_HEALTH_WORDS; ++i) CHECK_EQ(w[i], 0);
    seds_core_health_put_tlsf(w, 10, 20, 30, 4);
    CHECK_EQ(w[1], 3);
    CHECK_EQ(w[7], 10);
    CHECK_EQ(w[8], 20);
    CHECK_EQ(w[9], 30);
    CHECK_EQ(w[10], 4);

    int16_t c = 0;
    /* G4 factory points: 30 C / 130 C, VREF cal 1655 at 3.0 V */
    CHECK(seds_core_temperature_convert(1000, 1655, 1655, 1000, 1350, 30, 130, &c));
    CHECK_EQ(c, 3000);
    CHECK(seds_core_temperature_convert(1175, 1655, 1655, 1000, 1350, 30, 130, &c));
    CHECK_EQ(c, 8000);
    CHECK(!seds_core_temperature_convert(1000, 1655, 0xFFFF, 1000, 1350, 30, 130, &c)); /* erased */
    CHECK(!seds_core_temperature_convert(1000, 1655, 1655, 1350, 1000, 30, 130, &c));
    CHECK(!seds_core_temperature_convert(5000, 1655, 1655, 1000, 1350, 30, 130, &c)); /* > 150 C */
    CHECK(!seds_core_temperature_convert(1000, 1655, 1655, 1000, 1350, 30, 130, NULL));
    CHECK_EQ(seds_core_temperature_pack(2512, 150), (2512U << 16) | 0x100U | (2U << 9));
    CHECK_EQ(seds_core_temperature_pack(-500, 0), (0xFE0CU << 16) | 0x100U);
    CHECK_EQ(seds_core_temperature_pack(2512, 6001), 0);
    CHECK_EQ(seds_core_temperature_pack(15001, 0), 0);
}

int main(void)
{
    test_stamp();
    test_health();
    TEST_MAIN_END();
}
