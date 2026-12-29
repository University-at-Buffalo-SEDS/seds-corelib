/* The board header for the direct-call CRC32 build (SEDS_CORE_CRC32_HW_HEADER).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef FAKE_CRC32_HW_H
#define FAKE_CRC32_HW_H

#include <stddef.h>
#include <stdint.h>

uint32_t fake_crc32_hw(uint32_t crc, const uint8_t *data, size_t len);
void fake_crc32_setup(void);
#define SEDS_CORE_CRC32_HW_SETUP() fake_crc32_setup()

#endif
