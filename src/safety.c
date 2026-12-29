/* SEDS CoreLib SAFETY: declare the safety types, no-batch tuning.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#include "seds/core/safety.h"

#include "internal.h"

/* SEDSnet's urgent table holds 8 types. */
#define SEDS_CORE_URGENT_SLOTS 8U

static bool s_declared;

bool seds_core_safety_declared(void) { return s_declared; }

seds_core_status_t seds_core_declare_safety_types(const seds_core_safety_types_t *t)
{
    if (t == NULL) t = &seds_core__cfg.safety;
    s_declared = false;
    if (t->abort == 0U) return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "safety: no ABORT type given", 0U, 0);
    if (t->extra_count != 0U && t->extra == NULL) {
        return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "safety: extra types missing", 0U, 0);
    }

    uint32_t list[SEDS_CORE_URGENT_SLOTS];
    size_t n = 0U;
    const uint32_t fixed[4] = {t->abort, t->flight_command, t->valve_command, t->actuator_command};
    for (size_t i = 0U; i < 4U + (size_t)t->extra_count; ++i) {
        const uint32_t ty = i < 4U ? fixed[i] : t->extra[i - 4U];
        if (ty == 0U && i < 4U) continue; /* this board has no such type */
        bool seen = false;
        for (size_t j = 0U; j < n; ++j) seen = seen || list[j] == ty;
        if (seen) continue;
        if (n == SEDS_CORE_URGENT_SLOTS) {
            return SEDS_CORE_FAIL(SEDS_CORE_ERR_ARG, "safety: more than 8 types", ty, 0);
        }
        list[n++] = ty;
    }

    /* Check every type before declaring any. */
    for (size_t i = 0U; i < n; ++i) {
        if (!seds_dtype_exists(list[i])) {
            return SEDS_CORE_FAIL(SEDS_CORE_ERR_UNKNOWN_TYPE, "safety: type not in the schema", list[i], 0);
        }
    }
    for (size_t i = 0U; i < n; ++i) {
        if (!seds_dtype_set_scheduling_class(list[i], -1)) {
            return SEDS_CORE_FAIL(SEDS_CORE_ERR_URGENT_FULL, "safety: urgent table full", list[i], 0);
        }
    }
    s_declared = true;
    return SEDS_CORE_OK;
}

seds_core_status_t seds_core_tuning_no_batch(bool also_no_compress)
{
    SedsRuntimeTuningConfig tuning;
    SedsResult r = seds_get_runtime_tuning_config(&tuning);
    if (r != SEDS_OK) return SEDS_CORE_FAIL(SEDS_CORE_ERR_SEDSNET, "tuning: read refused", 0U, (int32_t)r);
    tuning.batch_max_delay_ms = 0U;
    if (also_no_compress) tuning.payload_compress_threshold = SIZE_MAX;
    r = seds_set_runtime_tuning_config(&tuning);
    if (r != SEDS_OK) return SEDS_CORE_FAIL(SEDS_CORE_ERR_SEDSNET, "tuning: write refused", 0U, (int32_t)r);
    return SEDS_CORE_OK;
}
