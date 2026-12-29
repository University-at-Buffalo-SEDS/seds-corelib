/* SEDS CoreLib CRC32: software CRC-32 and the guarded hardware path.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * Same code as the boards' board_crc32.c with the register access moved to
 * the board (seds_core_crc32_hw_fn). One try-lock covers a whole hardware
 * call; a caller that finds it held (another thread, or an ISR that
 * preempted a hardware call) computes in software, so the function never
 * blocks or masks interrupts and the hardware sequence is never interleaved. */
#include "seds/core/crc32.h"

#include <stdatomic.h>

#include "internal.h"

volatile uint8_t seds_core__crc32_state;
/* The hardware try-lock: 1 = free, 0 = in use or not installed (0 from boot
 * until a self-test passes), so one exchange tests both. */
static atomic_uint s_free;

#ifdef SEDS_CORE_CRC32_HW_HEADER
/* The board's header: defines SEDS_CORE_CRC32_HW (a function or a static
 * inline one) and, optionally, SEDS_CORE_CRC32_HW_SETUP() (the unit's clock
 * and polynomial set-up, run by seds_core_crc32_install()). */
#include SEDS_CORE_CRC32_HW_HEADER
#endif

#ifdef SEDS_CORE_CRC32_HW
/* Direct call: the board's function bound at build time (no pointer; LTO can
 * inline it). */
#ifndef SEDS_CORE_CRC32_HW_HEADER
uint32_t SEDS_CORE_CRC32_HW(uint32_t crc, const uint8_t *data, size_t len);
#endif
#define HW(crc_, data_, len_) SEDS_CORE_CRC32_HW((crc_), (data_), (len_))
#else
static seds_core_crc32_hw_fn s_hw;
#define HW(crc_, data_, len_) s_hw((crc_), (data_), (len_))
#endif

/* Reflected 0xEDB88320 table, four bits per step (64 bytes of flash). */
static const uint32_t k_crc_nibble[16] = {
    0x00000000UL, 0x1DB71064UL, 0x3B6E20C8UL, 0x26D930ACUL, 0x76DC4190UL, 0x6B6B51F4UL,
    0x4DB26158UL, 0x5005713CUL, 0xEDB88320UL, 0xF00F9344UL, 0xD6D6A3E8UL, 0xCB61B38CUL,
    0x9B64C2B0UL, 0x86D3D2D4UL, 0xA00AE278UL, 0xBDBDF21CUL,
};

uint32_t seds_core_crc32_sw(uint32_t crc, const uint8_t *data, size_t len)
{
    crc = ~crc;
    while (len-- != 0U) {
        crc ^= *data++;
        crc = (crc >> 4) ^ k_crc_nibble[crc & 15U];
        crc = (crc >> 4) ^ k_crc_nibble[crc & 15U];
    }
    return ~crc;
}

uint32_t seds_core_crc32(uint32_t crc, const uint8_t *data, size_t len)
{
    if (len == 0U) return crc;
    if (atomic_exchange_explicit(&s_free, 0U, memory_order_acquire) == 0U) {
        return seds_core_crc32_sw(crc, data, len);
    }
    crc = HW(crc, data, len);
    atomic_store_explicit(&s_free, 1U, memory_order_release);
    return crc;
}

#ifdef SEDS_CORE_CRC32_HW
#define TEST_HW(crc_, data_, len_) SEDS_CORE_CRC32_HW((crc_), (data_), (len_))
static bool self_test(void)
#else
#define TEST_HW(crc_, data_, len_) hw((crc_), (data_), (len_))
static bool self_test(seds_core_crc32_hw_fn hw)
#endif
{
    static const _Alignas(4) uint8_t k_vec[16] = {'1', '2', '3', '4', '5', '6', '7', '8',
                                                  '9', 'S', 'E', 'D', 'S', 0x00, 0x80, 0xFF};
    /* The check value anchors the unit to the IEEE CRC; the sweep then
     * compares it with the software path for every alignment and length up
     * to 12 bytes, each from a different seed, which also covers resuming a
     * split computation (the boards' separate split-call and software check
     * value tests add nothing to that, so they are left out). */
    if (TEST_HW(0U, k_vec, 9U) != 0xCBF43926UL) return false;
    for (uint32_t off = 0U; off < 4U; ++off) {
        for (uint32_t len = 0U; len <= 12U; ++len) {
            const uint32_t seed = 0x9E3779B9UL * (off * 13U + len + 1U);
            if (TEST_HW(seed, k_vec + off, len) != seds_core_crc32_sw(seed, k_vec + off, len)) return false;
        }
    }
    return true;
}

seds_core_status_t seds_core_crc32_install(seds_core_crc32_hw_fn hw)
{
    /* The unit stays off the fast path (s_free 0 since boot) until a
     * self-test passes; a failed one takes it off again. */
#ifdef SEDS_CORE_CRC32_HW_SETUP
    SEDS_CORE_CRC32_HW_SETUP();
#endif
#ifdef SEDS_CORE_CRC32_HW
    (void)hw; /* bound at build time */
    const bool ok = self_test();
#else
    if (hw == NULL) return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "crc32: no hardware function", 0U, 0);
    const bool ok = self_test(hw);
#endif
    seds_core__crc32_state = ok ? 1U : 2U;
    if (!ok) {
        /* Not a failure report: the software path is a complete CRC, and the
         * state says which one runs. */
        atomic_store_explicit(&s_free, 0U, memory_order_relaxed);
        return SEDS_CORE_ERR_ARG;
    }
#ifndef SEDS_CORE_CRC32_HW
    s_hw = hw;
#endif
    atomic_store_explicit(&s_free, 1U, memory_order_release);
    seds_set_crc32_fn(seds_core_crc32);
    return SEDS_CORE_OK;
}
