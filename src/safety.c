/* SEDS CoreLib SAFETY: declare the safety types, no-batch tuning.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * Self-contained: nothing here refers to the core (port, configuration,
 * router), so a board that only calls these two functions links only them
 * and the report hook (report.c). Failures are reported through
 * seds_core__report, which seds_core_init() sets. */
#include "seds/core/safety.h"

#include "internal.h"

/* The skip value is SEDSnet's error string type, never a safety type (see
 * port.h). */
_Static_assert(SEDS_CORE_SAFETY_NONE == (uint32_t)SEDS_DT_TELEMETRY_ERROR,
               "SEDS_CORE_SAFETY_NONE must be SEDSnet's TELEMETRY_ERROR type");

/* SEDSnet's urgent table holds 8 types. */
#define SEDS_CORE_URGENT_SLOTS 8U

static bool s_declared;
static uint32_t s_failed_type;

bool seds_core_safety_declared(void) { return s_declared; }
uint32_t seds_core_safety_failed_type(void) { return s_failed_type; }

seds_core_status_t seds_core_declare_safety_types(const seds_core_safety_types_t *t)
{
    s_declared = false;
    s_failed_type = 0U;
    if (t == NULL || t->ids == NULL || t->count == 0U || t->count > SEDS_CORE_URGENT_SLOTS || t->ids[0] == SEDS_CORE_SAFETY_NONE) {
        return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "safety: no ABORT type or bad table", 0U, 0);
    }
    /* Check every type before declaring any. */
    for (uint8_t i = 0U; i < t->count; ++i) {
        const uint32_t ty = t->ids[i];
        if (ty != SEDS_CORE_SAFETY_NONE && !seds_dtype_exists(ty)) {
            s_failed_type = ty;
            return SEDS_CORE_FAIL(SEDS_CORE_ERR_UNKNOWN_TYPE, "safety: type not in the schema", ty, 0);
        }
    }
    for (uint8_t i = 0U; i < t->count; ++i) {
        const uint32_t ty = t->ids[i];
        if (ty != SEDS_CORE_SAFETY_NONE && !seds_dtype_set_scheduling_class(ty, -1)) {
            s_failed_type = ty;
            return SEDS_CORE_FAIL(SEDS_CORE_ERR_URGENT_FULL, "safety: urgent table full", ty, 0);
        }
    }
    s_declared = true;
    return SEDS_CORE_OK;
}

seds_core_status_t seds_core_tuning_no_batch(bool also_no_compress)
{
    SedsRuntimeTuningConfig tuning;
    SedsResult r = seds_get_runtime_tuning_config(&tuning);
    if (r == SEDS_OK) {
        tuning.batch_max_delay_ms = 0U;
        if (also_no_compress) tuning.payload_compress_threshold = SIZE_MAX;
        r = seds_set_runtime_tuning_config(&tuning);
    }
    return r == SEDS_OK ? SEDS_CORE_OK : SEDS_CORE_FAIL(SEDS_CORE_ERR_SEDSNET, "tuning: refused", 0U, (int32_t)r);
}
