/* SEDS CoreLib HEALTH: the parts of the 24-word BOARD_HEALTH report that are
 * identical on every board (header only).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * Only what all seven boards share is here: the word positions, the first
 * five words, the TLSF words with their flag, and the die temperature
 * conversion and packing (board_temperature_math.h, identical on all seven).
 * Word 6 (PB and RF put more than the watchdog mask in it), the board flags
 * above bit 1 and the tagged words 13..22 stay with each board
 * (docs/migration.md). */
#ifndef SEDS_CORE_HEALTH_H
#define SEDS_CORE_HEALTH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SEDS_CORE_HEALTH_WORDS 24U

enum {
    SEDS_CORE_HEALTH_W_VERSION = 0,     /* 1 */
    SEDS_CORE_HEALTH_W_FLAGS = 1,       /* bit 0 TLSF words valid, bit 1 always set,
                                         * bits 8..31 die temperature (pack below) */
    SEDS_CORE_HEALTH_W_UPTIME_LO = 2,
    SEDS_CORE_HEALTH_W_UPTIME_HI = 3,
    SEDS_CORE_HEALTH_W_UPTIME_HZ = 4,
    SEDS_CORE_HEALTH_W_WDG_RESET = 5,   /* watchdog reset flags */
    SEDS_CORE_HEALTH_W_WDG_MASK = 6,    /* board-defined beyond bits 0..15 */
    SEDS_CORE_HEALTH_W_TLSF_LIVE = 7,
    SEDS_CORE_HEALTH_W_TLSF_PEAK = 8,
    SEDS_CORE_HEALTH_W_TLSF_REGION = 9,
    SEDS_CORE_HEALTH_W_TLSF_FAILURES = 10,
    SEDS_CORE_HEALTH_W_ADMISSION = 11,  /* seds_memory_admission_rejected() */
    SEDS_CORE_HEALTH_W_CAN_RX_DROPS = 12,
    SEDS_CORE_HEALTH_W_TAG_FIRST = 13,  /* 13..22: board blocks */
    SEDS_CORE_HEALTH_W_TAG_LAST = 22,
    SEDS_CORE_HEALTH_W_FAILURES = 23,   /* reports that failed to send */
};

#define SEDS_CORE_HEALTH_F_TLSF 0x1U
#define SEDS_CORE_HEALTH_F_BASE 0x2U

/* Zeroes the report and fills words 0..4 as every board does. */
static inline void seds_core_health_begin(uint32_t words[SEDS_CORE_HEALTH_WORDS], uint64_t uptime_ticks,
                                          uint32_t ticks_per_second)
{
    for (unsigned i = 0U; i < SEDS_CORE_HEALTH_WORDS; ++i) words[i] = 0U;
    words[SEDS_CORE_HEALTH_W_VERSION] = 1U;
    words[SEDS_CORE_HEALTH_W_FLAGS] = SEDS_CORE_HEALTH_F_BASE;
    words[SEDS_CORE_HEALTH_W_UPTIME_LO] = (uint32_t)uptime_ticks;
    words[SEDS_CORE_HEALTH_W_UPTIME_HI] = (uint32_t)(uptime_ticks >> 32U);
    words[SEDS_CORE_HEALTH_W_UPTIME_HZ] = ticks_per_second;
}

/* The TLSF counters (exact occupied bytes, never a heap walk) and their flag. */
static inline void seds_core_health_put_tlsf(uint32_t words[SEDS_CORE_HEALTH_WORDS], uint32_t live,
                                             uint32_t peak, uint32_t region, uint32_t failures)
{
    words[SEDS_CORE_HEALTH_W_FLAGS] |= SEDS_CORE_HEALTH_F_TLSF;
    words[SEDS_CORE_HEALTH_W_TLSF_LIVE] = live;
    words[SEDS_CORE_HEALTH_W_TLSF_PEAK] = peak;
    words[SEDS_CORE_HEALTH_W_TLSF_REGION] = region;
    words[SEDS_CORE_HEALTH_W_TLSF_FAILURES] = failures;
}

/* Die temperature in centidegrees C from the ADC temperature and VREFINT
 * codes and the factory calibration (ratio compensation works at either ADC
 * resolution: the factory VREF code scales the measured code to the
 * calibration scale). false for missing or erased calibration, or a result
 * outside -40..150 C. Identical to board_temperature_convert(). */
static inline bool seds_core_temperature_convert(uint32_t temp, uint32_t vref, uint16_t vref_cal,
                                                 uint16_t cal1, uint16_t cal2, int32_t cal1_c,
                                                 int32_t cal2_c, int16_t *out)
{
    if (!out || !vref || !temp || !vref_cal || vref_cal == UINT16_MAX || !cal1 || cal1 == UINT16_MAX ||
        cal2 <= cal1 || cal2 == UINT16_MAX)
        return false;
    const int64_t code = ((int64_t)temp * vref_cal + vref / 2U) / vref;
    const int64_t c = cal1_c * 100 + (code - cal1) * (cal2_c - cal1_c) * 100 / (cal2 - cal1);
    if (c < -4000 || c > 15000) return false;
    *out = (int16_t)c;
    return true;
}

/* Flags-word bits for the temperature: bit 8 valid, bits 9..15 age in 100 ms
 * units (rounded up), bits 16..31 signed centidegrees. 0 when older than 6 s
 * or out of range. Identical to board_temperature_pack(). */
static inline uint32_t seds_core_temperature_pack(int16_t centi_c, uint32_t age_ms)
{
    if (age_ms > 6000U || centi_c < -4000 || centi_c > 15000) return 0U;
    return ((uint32_t)(uint16_t)centi_c << 16U) | 0x100U | (((age_ms + 99U) / 100U) << 9U);
}

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_HEALTH_H */
