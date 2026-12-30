/* SEDS CoreLib LOG: formatted error strings over SEDSnet.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef SEDS_CORE_LOG_H
#define SEDS_CORE_LOG_H

#include <stdarg.h>
#include <stdbool.h>

#include "seds/core/port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Longest message in bytes; longer ones are cut to this length (and the
 * frame carries exactly the bytes kept). The format buffer (this + 1) is
 * on the caller's stack. */
#ifndef SEDS_CORE_LOG_MAX
#define SEDS_CORE_LOG_MAX 512
#endif

#if defined(__GNUC__) || defined(__clang__)
#define SEDS_CORE_PRINTF(fmt_, args_) __attribute__((format(printf, fmt_, args_)))
#else
#define SEDS_CORE_PRINTF(fmt_, args_)
#endif

/* Formats and sends one string of the configured log_error_type (router lock
 * taken through the port; the board's router_init runs when no router is set
 * yet). With SEDS_CORE_PORT_HEADER the type, lock and router are the board's,
 * bound at build time, and seds_core_init() is not needed. queue false: send now; true: queue. A format error sends an empty
 * string. Any type ID is sent, 0 (SEDS_DT_TELEMETRY_ERROR) included.
 * Returns the SEDSnet result; SEDS_BAD_ARG for a NULL fmt, log_enabled
 * false (or no seds_core_init() yet) or a refused lock, SEDS_ERR when no router can be made or
 * the lock is not released. Replaces log_error_{a,}synchronous. */
SedsResult seds_core_log_error(bool queue, const char *fmt, ...) SEDS_CORE_PRINTF(2, 3);
SedsResult seds_core_log_error_v(bool queue, const char *fmt, va_list args);
/* Same, caller holds the router lock. */
SedsResult seds_core_log_error_locked_v(bool queue, const char *fmt, va_list args);

/* Writes "Error: <SEDSnet's text for code>\r\n" to the port's log_sink
 * (SEDS_CORE_PORT_SINK when bound)
 * (print_telemetry_error). The text is cut at 95 bytes. Returns the result
 * of seds_error_to_string(), or the negative length query result. */
SedsResult seds_core_print_error(int32_t code);

#ifdef __cplusplus
}
#endif

#endif /* SEDS_CORE_LOG_H */
