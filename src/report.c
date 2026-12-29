/* SEDS CoreLib: the failure-report hook shared by SAFETY and CRC32.
 * SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
 *
 * Its own unit so SAFETY and CRC32 link without the core: NULL until
 * seds_core_init() points it at the core's reporter. */
#include "internal.h"

seds_core__report_fn seds_core__report;
