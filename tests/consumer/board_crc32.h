/* The consumer's CRC header for SEDS_CORE_CRC32_HW_HEADER: the routine as a
 * static inline function plus the unit set-up hook.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef CONSUMER_BOARD_CRC32_H
#define CONSUMER_BOARD_CRC32_H

#include <stddef.h>
#include <stdint.h>

extern int g_board_crc_setups;

static inline uint32_t board_crc32_hw(uint32_t crc, const uint8_t *data, size_t len)
{
    crc = ~crc;
    while (len-- != 0U) {
        crc ^= *data++;
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}

#define SEDS_CORE_CRC32_HW_SETUP() (++g_board_crc_setups)

#endif
