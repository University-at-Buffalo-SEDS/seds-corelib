/* SEDS CoreLib PERSIST: a small record kept as two copies, each with a
 * sequence number and a CRC, over the port's persist_get / persist_set.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * A store writes the copy that is not the newest valid one, so a write cut
 * by a reset leaves the previous value readable. A load returns the valid
 * copy with the newer sequence number. For small settings (a board's
 * underglow mode, buzzer, fill settings); not for ABORT or Launch marks. */
#ifndef SEDS_CORE_PERSIST_H
#define SEDS_CORE_PERSIST_H

#include <stdint.h>

#include "seds/core/port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Largest record payload in bytes. A store or load uses
 * SEDS_CORE_RECORD_MAX + 16 bytes of stack. */
#ifndef SEDS_CORE_RECORD_MAX
#define SEDS_CORE_RECORD_MAX 128
#endif

/* Stored copy: magic "SCR1", version, size, sequence, payload, CRC-32 of all
 * of it (little-endian, 16 bytes of overhead). */
#define SEDS_CORE_RECORD_OVERHEAD 16U

typedef struct {
    uint32_t key_a;   /* the two persist keys (different) */
    uint32_t key_b;
    uint16_t version; /* a copy with another version is not valid */
    uint16_t size;    /* payload bytes, 1..SEDS_CORE_RECORD_MAX */
} seds_core_record_t;

/* SEDS_CORE_OK (out filled, *seq_out set if not NULL), SEDS_CORE_ERR_NOT_FOUND
 * (neither copy stored), SEDS_CORE_ERR_CORRUPT (something stored, nothing
 * valid), SEDS_CORE_ERR_STORAGE, SEDS_CORE_ERR_NOT_READY (no persist_get),
 * SEDS_CORE_ERR_ARG / ERR_TOO_BIG. out is untouched unless OK. */
seds_core_status_t seds_core_record_load(const seds_core_record_t *rec, void *out, uint32_t *seq_out);

/* Writes in as the next sequence number into the copy that is not the newest
 * valid one. SEDS_CORE_OK, SEDS_CORE_ERR_STORAGE, SEDS_CORE_ERR_NOT_READY,
 * SEDS_CORE_ERR_ARG / ERR_TOO_BIG. */
seds_core_status_t seds_core_record_store(const seds_core_record_t *rec, const void *in);

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_PERSIST_H */
