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

static volatile uint8_t s_state;
static seds_core_crc32_hw_fn s_hw;
static atomic_flag s_busy = ATOMIC_FLAG_INIT;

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
    const seds_core_crc32_hw_fn hw = s_hw;
    if (hw == NULL || atomic_flag_test_and_set_explicit(&s_busy, memory_order_acquire)) {
        return seds_core_crc32_sw(crc, data, len);
    }
    crc = hw(crc, data, len);
    atomic_flag_clear_explicit(&s_busy, memory_order_release);
    return crc;
}

static bool self_test(seds_core_crc32_hw_fn hw)
{
    static const _Alignas(4) uint8_t k_vec[16] = {'1', '2', '3', '4', '5', '6', '7', '8',
                                                  '9', 'S', 'E', 'D', 'S', 0x00, 0x80, 0xFF};
    const uint32_t check = 0xCBF43926UL;
    if (seds_core_crc32_sw(0U, k_vec, 9U) != check) return false;
    if (hw(0U, k_vec, 9U) != check) return false;
    if (hw(hw(0U, k_vec, 3U), k_vec + 3, 6U) != check) return false;
    for (uint32_t off = 0U; off < 4U; ++off) {
        for (uint32_t len = 0U; len <= 12U; ++len) {
            const uint32_t seed = 0x9E3779B9UL * (off * 13U + len + 1U);
            if (hw(seed, k_vec + off, len) != seds_core_crc32_sw(seed, k_vec + off, len)) return false;
        }
    }
    return true;
}

seds_core_status_t seds_core_crc32_install(seds_core_crc32_hw_fn hw)
{
    if (hw == NULL) return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "crc32: no hardware function", 0U, 0);
    if (!self_test(hw)) {
        s_state = 2U;
        return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "crc32: hardware self-test failed", 0U, 0);
    }
    s_hw = hw;
    s_state = 1U;
    seds_set_crc32_fn(seds_core_crc32);
    return SEDS_CORE_OK;
}

uint8_t seds_core_crc32_state(void) { return s_state; }
