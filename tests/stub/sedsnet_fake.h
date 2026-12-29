/* Recording fake of the SEDSnet calls corelib makes (unit tests only).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDSNET_FAKE_H
#define SEDSNET_FAKE_H

#include "sedsnet.h"

#define FAKE_MAX_TYPES 16
#define FAKE_URGENT_SLOTS 8

typedef struct {
    /* schema */
    uint32_t known[FAKE_MAX_TYPES];
    int known_count;
    /* urgent table, as SEDSnet's (8 slots, idempotent) */
    uint32_t urgent[FAKE_URGENT_SLOTS];
    int set_class_calls;
    /* tuning */
    SedsRuntimeTuningConfig tuning;
    SedsResult tuning_get_result, tuning_set_result;
    int tuning_set_calls;
    /* crc */
    SedsCrc32Fn crc_fn;
    /* last log */
    SedsResult log_result;
    int log_calls;
    SedsDataType log_type;
    size_t log_len;
    char log_bytes[2048];
    int log_queue;
    SedsElemKind log_kind;
    const SedsRouter *log_router;
    /* pumps */
    int tx_calls, rx_calls, tx_timeout_calls, rx_timeout_calls;
    uint32_t last_timeout;
    /* time */
    bool net_time_valid;
    uint64_t net_time_ms;
    int datetime_calls;
    int32_t dt_year;
    uint8_t dt_month, dt_day, dt_hour, dt_minute, dt_second;
    uint16_t dt_ms;
    int timesync_calls;
    uint32_t ts_role;
    uint64_t ts_priority, ts_timeout, ts_announce, ts_request;
} fake_sedsnet_t;

extern fake_sedsnet_t g_fake;

void fake_reset(void);
void fake_add_type(uint32_t ty);
bool fake_is_urgent(uint32_t ty);
int fake_urgent_count(void);

#endif
