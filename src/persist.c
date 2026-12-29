/* SEDS CoreLib PERSIST: two copies with sequence number and CRC.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "seds/core/persist.h"

#include <string.h>

#include "seds/core/crc32.h"
#include "internal.h"

#define REC_MAGIC 0x31524353UL /* "SCR1" little-endian */
#define REC_HEADER 12U         /* magic, version, size, seq */

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static seds_core_status_t check_args(const seds_core_record_t *rec)
{
    if (rec == NULL || rec->key_a == rec->key_b || rec->size == 0U) return SEDS_CORE_ERR_ARG;
    if (rec->size > SEDS_CORE_RECORD_MAX) return SEDS_CORE_ERR_TOO_BIG;
    return SEDS_CORE_OK;
}

typedef enum { COPY_ABSENT, COPY_BAD, COPY_VALID } copy_state_t;

/* Reads one copy into buf (size + 16 bytes). Storage errors return < 0. */
static int read_copy(const seds_core_record_t *rec, uint32_t key, uint8_t *buf, copy_state_t *state,
                     uint32_t *seq)
{
    const size_t want = (size_t)rec->size + SEDS_CORE_RECORD_OVERHEAD;
    size_t len = want;
    const int r = seds_core__port.persist_get(seds_core__port.ctx, key, buf, &len);
    if (r < 0) return r;
    if (r == SEDS_CORE_PERSIST_ABSENT) {
        *state = COPY_ABSENT;
        return 0;
    }
    *state = COPY_BAD;
    if (r != SEDS_CORE_PERSIST_FOUND || len != want) return 0;
    const uint32_t vs = get32(buf + 4);
    if (get32(buf) != REC_MAGIC || (uint16_t)vs != rec->version || (uint16_t)(vs >> 16) != rec->size) {
        return 0;
    }
    if (seds_core_crc32_sw(0U, buf, want - 4U) != get32(buf + want - 4U)) return 0;
    *seq = get32(buf + 8);
    *state = COPY_VALID;
    return 0;
}

/* Which copy is newest: 0 = A, 1 = B, -1 = none valid. Serial-number order,
 * so the sequence may wrap. */
static int newest(copy_state_t a, uint32_t seq_a, copy_state_t b, uint32_t seq_b)
{
    if (a == COPY_VALID && b == COPY_VALID) return (int32_t)(seq_b - seq_a) > 0 ? 1 : 0;
    if (a == COPY_VALID) return 0;
    if (b == COPY_VALID) return 1;
    return -1;
}

seds_core_status_t seds_core_record_load(const seds_core_record_t *rec, void *out, uint32_t *seq_out)
{
    seds_core_status_t st = check_args(rec);
    if (st != SEDS_CORE_OK || out == NULL) return st != SEDS_CORE_OK ? st : SEDS_CORE_ERR_ARG;
    if (seds_core__port.persist_get == NULL) return SEDS_CORE_ERR_NOT_READY;

    uint8_t a[SEDS_CORE_RECORD_MAX + SEDS_CORE_RECORD_OVERHEAD];
    uint8_t b[SEDS_CORE_RECORD_MAX + SEDS_CORE_RECORD_OVERHEAD];
    copy_state_t sa, sb;
    uint32_t qa = 0U, qb = 0U;
    if (read_copy(rec, rec->key_a, a, &sa, &qa) < 0 || read_copy(rec, rec->key_b, b, &sb, &qb) < 0) {
        return SEDS_CORE_ERR_STORAGE;
    }
    const int pick = newest(sa, qa, sb, qb);
    if (pick < 0) return (sa == COPY_ABSENT && sb == COPY_ABSENT) ? SEDS_CORE_ERR_NOT_FOUND : SEDS_CORE_ERR_CORRUPT;
    memcpy(out, (pick == 0 ? a : b) + REC_HEADER, rec->size);
    if (seq_out != NULL) *seq_out = pick == 0 ? qa : qb;
    return SEDS_CORE_OK;
}

seds_core_status_t seds_core_record_store(const seds_core_record_t *rec, const void *in)
{
    seds_core_status_t st = check_args(rec);
    if (st != SEDS_CORE_OK || in == NULL) return st != SEDS_CORE_OK ? st : SEDS_CORE_ERR_ARG;
    if (seds_core__port.persist_get == NULL || seds_core__port.persist_set == NULL) {
        return SEDS_CORE_ERR_NOT_READY;
    }

    uint8_t buf[SEDS_CORE_RECORD_MAX + SEDS_CORE_RECORD_OVERHEAD];
    copy_state_t sa, sb;
    uint32_t qa = 0U, qb = 0U;
    if (read_copy(rec, rec->key_a, buf, &sa, &qa) < 0 || read_copy(rec, rec->key_b, buf, &sb, &qb) < 0) {
        return SEDS_CORE_ERR_STORAGE;
    }
    const int pick = newest(sa, qa, sb, qb);
    const uint32_t seq = pick < 0 ? 1U : (pick == 0 ? qa : qb) + 1U;
    const uint32_t key = pick == 0 ? rec->key_b : rec->key_a;

    const size_t total = (size_t)rec->size + SEDS_CORE_RECORD_OVERHEAD;
    put32(buf, REC_MAGIC);
    put32(buf + 4, (uint32_t)rec->version | ((uint32_t)rec->size << 16));
    put32(buf + 8, seq);
    memcpy(buf + REC_HEADER, in, rec->size);
    put32(buf + total - 4U, seds_core_crc32_sw(0U, buf, total - 4U));
    if (seds_core__port.persist_set(seds_core__port.ctx, key, buf, total) < 0) return SEDS_CORE_ERR_STORAGE;
    return SEDS_CORE_OK;
}
