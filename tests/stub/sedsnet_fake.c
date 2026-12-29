/* Recording fake of the SEDSnet calls corelib makes (unit tests only).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "sedsnet_fake.h"

#include <stdio.h>

fake_sedsnet_t g_fake;

void fake_reset(void)
{
    memset(&g_fake, 0, sizeof g_fake);
    g_fake.tuning.payload_compress_threshold = 128U;
    g_fake.tuning.reliable_retransmit_ms = 400U;
    g_fake.tuning.batch_max_delay_ms = 20U;
    g_fake.tuning.batch_bypass_priority = 200U;
}

void fake_add_type(uint32_t ty) { g_fake.known[g_fake.known_count++] = ty; }

bool fake_is_urgent(uint32_t ty)
{
    for (int i = 0; i < FAKE_URGENT_SLOTS; ++i)
        if (g_fake.urgent[i] == ty + 1U) return true;
    return false;
}

int fake_urgent_count(void)
{
    int n = 0;
    for (int i = 0; i < FAKE_URGENT_SLOTS; ++i) n += g_fake.urgent[i] != 0U;
    return n;
}

void seds_set_crc32_fn(SedsCrc32Fn fn) { g_fake.crc_fn = fn; }

SedsResult seds_get_runtime_tuning_config(SedsRuntimeTuningConfig *out)
{
    if (g_fake.tuning_get_result != SEDS_OK) return g_fake.tuning_get_result;
    *out = g_fake.tuning;
    return SEDS_OK;
}

SedsResult seds_set_runtime_tuning_config(const SedsRuntimeTuningConfig *cfg)
{
    ++g_fake.tuning_set_calls;
    if (g_fake.tuning_set_result != SEDS_OK) return g_fake.tuning_set_result;
    g_fake.tuning = *cfg;
    return SEDS_OK;
}

bool seds_dtype_exists(uint32_t ty)
{
    for (int i = 0; i < g_fake.known_count; ++i)
        if (g_fake.known[i] == ty) return true;
    return false;
}

/* SEDSnet's set_type_scheduling_class(), without the type check (SEDSnet has none). */
bool seds_dtype_set_scheduling_class(uint32_t ty, int8_t scheduling_class)
{
    ++g_fake.set_class_calls;
    const uint32_t key = ty + 1U;
    if (scheduling_class >= 0) {
        for (int i = 0; i < FAKE_URGENT_SLOTS; ++i)
            if (g_fake.urgent[i] == key) g_fake.urgent[i] = 0U;
        return true;
    }
    if (fake_is_urgent(ty)) return true;
    for (int i = 0; i < FAKE_URGENT_SLOTS; ++i) {
        if (g_fake.urgent[i] == 0U) {
            g_fake.urgent[i] = key;
            return true;
        }
    }
    return false;
}

int32_t seds_error_to_string_len(const int32_t error_code)
{
    char tmp[64];
    return snprintf(tmp, sizeof tmp, "fake error %d", (int)error_code) + 1;
}

int32_t seds_error_to_string(int32_t error_code, char *buf, size_t buf_len)
{
    const int n = snprintf(buf, buf_len, "fake error %d", (int)error_code);
    return (size_t)n < buf_len ? SEDS_OK : n + 1;
}

static SedsResult record(SedsRouter *r, SedsDataType ty, const void *data, size_t len, int queue)
{
    ++g_fake.log_calls;
    g_fake.log_router = r;
    g_fake.log_type = ty;
    g_fake.log_len = len;
    g_fake.log_queue = queue;
    if (len <= sizeof g_fake.log_bytes) memcpy(g_fake.log_bytes, data, len);
    return g_fake.log_result;
}

SedsResult seds_router_log_typed_ex(SedsRouter *r, SedsDataType ty, const void *data, size_t count,
                                    size_t elem_size, SedsElemKind elem_kind, const uint64_t *timestamp_ms_opt,
                                    int queue)
{
    (void)timestamp_ms_opt;
    g_fake.log_kind = elem_kind;
    return record(r, ty, data, count * elem_size, queue);
}

SedsResult seds_router_log_typed(SedsRouter *r, SedsDataType ty, const void *data, size_t count, size_t elem_size,
                                 SedsElemKind elem_kind)
{
    return seds_router_log_typed_ex(r, ty, data, count, elem_size, elem_kind, NULL, 0);
}

SedsResult seds_router_log_queue_typed(SedsRouter *r, SedsDataType ty, const void *data, size_t count,
                                       size_t elem_size, SedsElemKind elem_kind)
{
    return seds_router_log_typed_ex(r, ty, data, count, elem_size, elem_kind, NULL, 1);
}

SedsResult seds_router_log_string_ex(SedsRouter *r, SedsDataType ty, const char *bytes, size_t len,
                                     const uint64_t *timestamp_ms_opt, int queue)
{
    (void)timestamp_ms_opt;
    return record(r, ty, bytes, len, queue);
}

SedsResult seds_router_log_bytes_ex(SedsRouter *r, SedsDataType ty, const uint8_t *data, size_t len,
                                    const uint64_t *timestamp_ms_opt, int queue)
{
    (void)timestamp_ms_opt;
    return record(r, ty, data, len, queue);
}

SedsResult seds_router_process_tx_queue(SedsRouter *r)
{
    (void)r;
    ++g_fake.tx_calls;
    return SEDS_OK;
}

SedsResult seds_router_process_rx_queue(SedsRouter *r)
{
    (void)r;
    ++g_fake.rx_calls;
    return SEDS_OK;
}

SedsResult seds_router_process_tx_queue_with_timeout(SedsRouter *r, uint32_t timeout_ms)
{
    (void)r;
    ++g_fake.tx_timeout_calls;
    g_fake.last_timeout = timeout_ms;
    return SEDS_OK;
}

SedsResult seds_router_process_rx_queue_with_timeout(SedsRouter *r, uint32_t timeout_ms)
{
    (void)r;
    ++g_fake.rx_timeout_calls;
    g_fake.last_timeout = timeout_ms;
    return SEDS_OK;
}

SedsResult seds_router_get_network_time_ms(SedsRouter *r, uint64_t *out_ms)
{
    (void)r;
    if (!g_fake.net_time_valid) return SEDS_ERR;
    *out_ms = g_fake.net_time_ms;
    return SEDS_OK;
}

SedsResult seds_router_set_local_network_datetime_millis(SedsRouter *r, int32_t year, uint8_t month, uint8_t day,
                                                         uint8_t hour, uint8_t minute, uint8_t second,
                                                         uint16_t millisecond)
{
    (void)r;
    ++g_fake.datetime_calls;
    g_fake.dt_year = year;
    g_fake.dt_month = month;
    g_fake.dt_day = day;
    g_fake.dt_hour = hour;
    g_fake.dt_minute = minute;
    g_fake.dt_second = second;
    g_fake.dt_ms = millisecond;
    return SEDS_OK;
}

SedsResult seds_router_configure_timesync(SedsRouter *r, bool enabled, uint32_t role, uint64_t priority,
                                          uint64_t source_timeout_ms, uint64_t announce_interval_ms,
                                          uint64_t request_interval_ms)
{
    (void)r;
    (void)enabled;
    ++g_fake.timesync_calls;
    g_fake.ts_role = role;
    g_fake.ts_priority = priority;
    g_fake.ts_timeout = source_timeout_ms;
    g_fake.ts_announce = announce_interval_ms;
    g_fake.ts_request = request_interval_ms;
    return SEDS_OK;
}
