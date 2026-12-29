/* SEDS CoreLib STAMP: a SEDSnet network stamp as one ordered 64-bit key
 * (header only). SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * Layout: the time-base epoch in bits 48..63, the millisecond stamp in bits
 * 0..47 (Unix ms reach 2^48 in the year 10889). Unsigned order of keys is
 * seds_stamp_cmp() order, so stored marks (replay floor, command cutoff,
 * recovery floor, last applied stamp) keep 8-byte fields and plain
 * comparisons across network time steps. A mark stored before epochs
 * existed (plain ms) reads as epoch 0.
 *
 * Invalid = 0: a zero stamp and an out-of-range stamp (ms >= 2^48) both give
 * 0, "no stamp". This is the FC/PB/RF layout; AB/DAQ/GW used UINT64_MAX for
 * out of range and VB used a 47-bit layout (docs/migration.md). Freshness is
 * never judged from a key: use SEDSnet's stamp window with the epoch and ms. */
#ifndef SEDS_CORE_STAMP_H
#define SEDS_CORE_STAMP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SEDS_CORE_STAMP_MS_BITS 48U
#define SEDS_CORE_STAMP_MS_MASK ((UINT64_C(1) << SEDS_CORE_STAMP_MS_BITS) - 1U)
#define SEDS_CORE_STAMP_NONE UINT64_C(0)

static inline uint64_t seds_core_stamp_key(uint16_t epoch, uint64_t ms)
{
    return (ms == 0U || ms > SEDS_CORE_STAMP_MS_MASK)
               ? SEDS_CORE_STAMP_NONE
               : (((uint64_t)epoch << SEDS_CORE_STAMP_MS_BITS) | ms);
}
static inline uint16_t seds_core_stamp_epoch(uint64_t key)
{
    return (uint16_t)(key >> SEDS_CORE_STAMP_MS_BITS);
}
static inline uint64_t seds_core_stamp_ms(uint64_t key) { return key & SEDS_CORE_STAMP_MS_MASK; }

/* The key of a packet view handed out by SEDSnet (time_epoch, timestamp). */
#define SEDS_CORE_STAMP_OF(view) seds_core_stamp_key((view)->time_epoch, (view)->timestamp)

/* Migration only (docs/migration.md): a key stored in ValveBoard26's old
 * 47-bit layout (epoch in bits 47..62, 0 = none, UINT64_MAX = invalid) in
 * this layout. Returns 0 for none and invalid. Using it on VB's persisted
 * marks is on the ABORT/Launch path and needs Rylan's yes. */
static inline uint64_t seds_core_stamp_from_vb47(uint64_t key47)
{
    if (key47 == 0U || key47 == UINT64_MAX || (key47 >> 63) != 0U) return SEDS_CORE_STAMP_NONE;
    return seds_core_stamp_key((uint16_t)(key47 >> 47), key47 & ((UINT64_C(1) << 47) - 1U));
}

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_STAMP_H */
