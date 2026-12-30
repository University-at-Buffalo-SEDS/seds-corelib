/* SEDS CoreLib LOG: formatted error strings over SEDSnet.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * Six boards' log_error_impl_locked() clamped the buffer to 512 bytes but
 * sent vsnprintf's untruncated return value as the length, reading past the
 * buffer for longer messages. Here the length sent is always the length
 * kept (FlightComputer26's fix). */
#include "seds/core/log.h"

#include <stdio.h>

#include "internal.h"

/* 1: send with seds_router_log_bytes_ex (as FlightComputer26), 0: with
 * seds_router_log_string_ex (as the other boards). Same frame either way. */
#ifndef SEDS_CORE_LOG_USE_BYTES
#define SEDS_CORE_LOG_USE_BYTES 0
#endif

#ifdef SEDS_CORE_PORT_HEADER
#ifndef SEDS_CORE_LOG_ERROR_TYPE
#error "LOG with SEDS_CORE_PORT_HEADER: the header must define SEDS_CORE_LOG_ERROR_TYPE"
#endif
#define LOG_TYPE() ((uint32_t)(SEDS_CORE_LOG_ERROR_TYPE))
#define LOG_ENABLED() true
#else
#define LOG_TYPE() (seds_core__cfg.log_error_type)
#define LOG_ENABLED() (seds_core__cfg.log_enabled)
#endif
/* Any type ID is valid, 0 included: SEDSnet's built-in
 * SEDS_DT_TELEMETRY_ERROR is 0 (0.1.0 refused it and dropped every error
 * string). */

SedsResult seds_core_log_error_locked_v(bool queue, const char *fmt, va_list args)
{
    char buf[SEDS_CORE_LOG_MAX + 1];
    if (fmt == NULL || !LOG_ENABLED()) return SEDS_BAD_ARG;
    SedsRouter *router = SEDS_CORE__ROUTER();
    if (router == NULL) return SEDS_ERR;

    const int written = vsnprintf(buf, sizeof buf, fmt, args);
    /* vsnprintf reports the untruncated length: never send past buf. */
    const size_t len = written < 0                         ? 0U
                       : (size_t)written < sizeof buf - 1U ? (size_t)written
                                                           : sizeof buf - 1U;
#if SEDS_CORE_LOG_USE_BYTES
    return seds_router_log_bytes_ex(router, (SedsDataType)LOG_TYPE(),
                                    (const uint8_t *)buf, len, NULL, queue ? 1 : 0);
#else
    return seds_router_log_string_ex(router, (SedsDataType)LOG_TYPE(), buf, len, NULL,
                                     queue ? 1 : 0);
#endif
}

SedsResult seds_core_log_error_v(bool queue, const char *fmt, va_list args)
{
    if (!SEDS_CORE__ENTER()) return SEDS_BAD_ARG;
    SedsResult result = seds_core_log_error_locked_v(queue, fmt, args);
    if (!SEDS_CORE__LEAVE() && result == SEDS_OK) return SEDS_ERR;
    return result;
}

SedsResult seds_core_log_error(bool queue, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    SedsResult result = seds_core_log_error_v(queue, fmt, args);
    va_end(args);
    return result;
}

SedsResult seds_core_print_error(int32_t code)
{
    char line[7 + 96 + 2] = "Error: ";
    const int32_t need = seds_error_to_string_len(code);
    if (need <= 0) return (SedsResult)need;
    const int32_t res = (int32_t)seds_error_to_string(code, line + 7, 96U);
    /* SEDSnet 11.1 returns the needed length (> 0) for a cut text; the
     * prefix written is still NUL-terminated. */
    if (res < 0) return (SedsResult)res;
    size_t n = 7U;
    while (n < 7U + 95U && line[n] != '\0') ++n;
    line[n++] = '\r';
    line[n++] = '\n';
    SEDS_CORE__SINK(line, n);
    return res == 0 ? SEDS_OK : (SedsResult)res;
}
