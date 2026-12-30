/* The consumer's build-time port for SEDS_CORE_PORT_HEADER: LOG and ROUTER
 * reach the board's router, lock and UART without seds_core_init().
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef CONSUMER_BOARD_PORT_H
#define CONSUMER_BOARD_PORT_H

#include <stdbool.h>
#include <stddef.h>

#include "sedsnet.h"

extern SedsRouter *g_board_router;
extern int g_board_locks;
bool board_lock(void);
bool board_unlock(void);
void board_uart(const char *text, size_t len);

#define SEDS_CORE_PORT_ROUTER() (g_board_router)
#define SEDS_CORE_PORT_LOCK() board_lock()
#define SEDS_CORE_PORT_UNLOCK() board_unlock()
#define SEDS_CORE_PORT_SINK(text_, len_) board_uart((text_), (len_))
#define SEDS_CORE_LOG_ERROR_TYPE SEDS_DT_TELEMETRY_ERROR /* SEDSnet's built-in type 0 */

#endif
