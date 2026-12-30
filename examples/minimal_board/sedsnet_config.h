/* Example stand-in for a board's generated sedsnet_config.h (synthetic IDs).
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE) */
#ifndef EXAMPLE_SEDSNET_CONFIG_H
#define EXAMPLE_SEDSNET_CONFIG_H
#include <stdint.h>
#define SEDS_DT_ABORT ((uint32_t)0x0A000001U)
#define SEDS_DT_FLIGHT_COMMAND ((uint32_t)0x0A000002U)
#define SEDS_DT_VALVE_COMMAND ((uint32_t)0x0A000003U)
#define SEDS_DT_ACTUATOR_COMMAND ((uint32_t)0x0A000004U)
/* SEDS_DT_TELEMETRY_ERROR is SEDSnet's built-in type 0 (sedsnet.h); boards
 * do not redefine it. */
#endif
