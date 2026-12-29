/* SEDS CoreLib CRC32: SEDSnet's frame CRC-32 (IEEE, zlib-incremental), with
 * an optional hardware unit supplied by the board.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDS_CORE_CRC32_H
#define SEDS_CORE_CRC32_H

#include <stddef.h>
#include <stdint.h>

#include "seds/core/port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* CRC of the bytes already covered by crc followed by len bytes at data
 * (crc 0 to start; same contract as SedsCrc32Fn and zlib's crc32()). 64-byte
 * nibble table. */
uint32_t seds_core_crc32_sw(uint32_t crc, const uint8_t *data, size_t len);

/* The board's hardware unit (STM32 CRC peripheral), same contract. Called
 * only while corelib holds the unit's try-lock, so it never runs twice at
 * once; it may assume the unit is set up (clock, polynomial). */
typedef uint32_t (*seds_core_crc32_hw_fn)(uint32_t crc, const uint8_t *data, size_t len);

/* Direct-call build (CMake SEDS_CORE_CRC32_HW_FN=<board function>, which
 * defines SEDS_CORE_CRC32_HW for crc32.c): the board's function is called by
 * name, with no pointer, so a board pays what its own board_crc32.c cost.
 * Then seds_core_crc32_install() ignores its argument (pass NULL).
 *
 * Self-tests hw (the check value, then against the software path for every
 * alignment and length up to 12 bytes from varying seeds) and, only if it
 * passes, makes it the hardware path of seds_core_crc32() and installs
 * seds_core_crc32() with
 * seds_set_crc32_fn(). On a failed self-test SEDSnet keeps its software
 * default: returns SEDS_CORE_ERR_ARG and seds_core_crc32_state() says 2 (not
 * a failure report: software is a complete CRC). hw NULL (pointer build):
 * ERR_ARG, reported. Call it from main() before the scheduler starts and
 * before any router. */
seds_core_status_t seds_core_crc32_install(seds_core_crc32_hw_fn hw);

/* SedsCrc32Fn: the hardware path when installed and free, else software.
 * Never blocks or masks interrupts (a caller that finds the unit busy, e.g.
 * an ISR that preempted a hardware call, computes in software). */
uint32_t seds_core_crc32(uint32_t crc, const uint8_t *data, size_t len);

/* 0 before install, 1 hardware installed, 2 self-test failed (software). */
extern volatile uint8_t seds_core__crc32_state;
static inline uint8_t seds_core_crc32_state(void) { return seds_core__crc32_state; }

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_CRC32_H */
