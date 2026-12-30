/* Unit-test stand-in for SEDSnet's C-Headers/sedsnet.h: only the declarations
 * corelib uses, with the same signatures and values as SEDSnet 11.0/11.1
 * (the integration build compiles corelib against the real header, which
 * catches any drift). The fake implementation is tests/stub/sedsnet_fake.c.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDSNET_C_H
#define SEDSNET_C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum SedsResult {
    SEDS_OK = 0,
    SEDS_ERR = -1,
    SEDS_GENERIC_ERROR = -2,
    SEDS_INVALID_TYPE = -3,
    SEDS_SIZE_MISMATCH = -4,
    SEDS_SIZE_MISMATCH_ERROR = -5,
    SEDS_EMPTY_ENDPOINTS = -6,
    SEDS_TIMESTAMP_INVALID = -7,
    SEDS_MISSING_PAYLOAD = -8,
    SEDS_HANDLER_ERROR = -9,
    SEDS_BAD_ARG = -10,
    SEDS_PERMISSION_DENIED = -11,
} SedsResult;

typedef uint32_t SedsDataType;
enum {
  /* Built-in TelemetryError (as in SEDSnet: type 0) */
  SEDS_DT_TELEMETRY_ERROR = 0,
};
typedef struct SedsRouter SedsRouter;

typedef enum SedsElemKind { SEDS_EK_UNSIGNED = 0, SEDS_EK_SIGNED = 1, SEDS_EK_FLOAT = 2 } SedsElemKind;

typedef uint32_t (*SedsCrc32Fn)(uint32_t crc, const uint8_t *data, size_t len);
void seds_set_crc32_fn(SedsCrc32Fn fn);

typedef struct SedsRuntimeTuningConfig {
    size_t payload_compress_threshold;
    size_t static_string_length;
    size_t static_hex_length;
    size_t string_precision;
    size_t max_handler_retries;
    uint32_t reliable_retransmit_ms;
    uint32_t reliable_max_retries;
    size_t reliable_max_pending;
    size_t reliable_max_return_routes;
    size_t reliable_max_end_to_end_pending;
    size_t reliable_max_end_to_end_ack_cache;
    uint32_t batch_max_delay_ms;
    uint32_t batch_bypass_priority;
    size_t batch_max_bytes;
    size_t batch_zstd_min_items;
} SedsRuntimeTuningConfig;

SedsResult seds_get_runtime_tuning_config(SedsRuntimeTuningConfig *out);
SedsResult seds_set_runtime_tuning_config(const SedsRuntimeTuningConfig *cfg);

bool seds_dtype_exists(uint32_t ty);
bool seds_dtype_set_scheduling_class(uint32_t ty, int8_t scheduling_class);

int32_t seds_error_to_string_len(const int32_t error_code);
int32_t seds_error_to_string(int32_t error_code, char *buf, size_t buf_len);

SedsResult seds_router_log_typed_ex(SedsRouter *r, SedsDataType ty, const void *data, size_t count,
                                    size_t elem_size, SedsElemKind elem_kind, const uint64_t *timestamp_ms_opt,
                                    int queue);
SedsResult seds_router_log_typed(SedsRouter *r, SedsDataType ty, const void *data, size_t count, size_t elem_size,
                                 SedsElemKind elem_kind);
SedsResult seds_router_log_queue_typed(SedsRouter *r, SedsDataType ty, const void *data, size_t count,
                                       size_t elem_size, SedsElemKind elem_kind);
SedsResult seds_router_log_string_ex(SedsRouter *r, SedsDataType ty, const char *bytes, size_t len,
                                     const uint64_t *timestamp_ms_opt, int queue);
SedsResult seds_router_log_bytes_ex(SedsRouter *r, SedsDataType ty, const uint8_t *data, size_t len,
                                    const uint64_t *timestamp_ms_opt, int queue);
SedsResult seds_router_process_tx_queue(SedsRouter *r);
SedsResult seds_router_process_rx_queue(SedsRouter *r);
SedsResult seds_router_process_tx_queue_with_timeout(SedsRouter *r, uint32_t timeout_ms);
SedsResult seds_router_process_rx_queue_with_timeout(SedsRouter *r, uint32_t timeout_ms);
SedsResult seds_router_get_network_time_ms(SedsRouter *r, uint64_t *out_ms);
SedsResult seds_router_set_local_network_datetime_millis(SedsRouter *r, int32_t year, uint8_t month, uint8_t day,
                                                         uint8_t hour, uint8_t minute, uint8_t second,
                                                         uint16_t millisecond);
SedsResult seds_router_configure_timesync(SedsRouter *r, bool enabled, uint32_t role, uint64_t priority,
                                          uint64_t source_timeout_ms, uint64_t announce_interval_ms,
                                          uint64_t request_interval_ms);

#ifdef __cplusplus
}
#endif

#endif /* SEDSNET_C_H */
