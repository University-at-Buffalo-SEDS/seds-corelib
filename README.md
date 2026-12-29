# SEDS CoreLib

The shared application layer of the SEDS boards: the platform-independent
firmware code that every board carried its own copy of (with its own copy of
the tests), in one place, on top of SEDSnet.

- **Layering.** SEDSnet stays generic. CoreLib may know the SEDS safety types
  (ABORT and the command types) and board roles. Hardware (HAL, ThreadX,
  registers) stays in each board's port, a struct of function pointers.
  ABORT *decisions* (which ABORT counts, A20/A25, the VB automatic marker, the
  AB overpressure flag, the FC source checks) stay in each board: CoreLib
  holds only plumbing.
- **C11, static state, no heap.** One header, one init call, defaults that
  match what the boards do today.
- **Modules are CMake options**, so a board builds only what it uses. Every
  module is compiled with the board's toolchain and flags (`-Os`, LTO).

License: GPLv2 (as SEDSnet, SEDS LaunchCore and SEDS SparkCore).

## Modules (v0.1.0)

| module | option | what | replaces on the boards |
|---|---|---|---|
| SAFETY | always | `seds_core_declare_safety_types()`, `seds_core_tuning_no_batch()` | the two unchecked `(void)seds_dtype_set_scheduling_class()` lines and the tuning block |
| STAMP | `SEDS_CORE_WITH_STAMP` | 48-bit network stamp key, invalid = 0 (header only) | `network_stamp.h`, `board_stamp.h` |
| CRC32 | `SEDS_CORE_WITH_CRC32` | SEDSnet frame CRC-32, self-tested hardware path from the port | `board_crc32.c` (all but the register access) |
| LOG | `SEDS_CORE_WITH_LOG` | formatted error strings; the length sent is the length kept | `log_error_*`, `print_telemetry_error` |
| PERSIST | `SEDS_CORE_WITH_PERSIST` | small record as two copies with sequence and CRC | new (for settings such as underglow, buzzer) |
| HEALTH | `SEDS_CORE_WITH_HEALTH` | shared BOARD_HEALTH words, die temperature convert/pack (header only) | `board_temperature_math.h`, the first words of `board_health.c` |
| ROUTER | `SEDS_CORE_WITH_ROUTER` | locked SEDSnet wrappers, queue pumps, time sync setup, local Unix time | the identical wrappers in `telemetry.c` |

All modules are on by default. Two size options: `SEDS_CORE_FAIL_TEXT=OFF`
leaves the failure texts out (the report still carries the status, type and
SEDSnet code) and `SEDS_CORE_LOG_USE_BYTES=ON` makes LOG send with
`seds_router_log_bytes_ex` (as the FC does) instead of `log_string_ex`.
Per-module sizes, compared with the board code each replaces, are in
[docs/migration.md](docs/migration.md#sizes). Not in v0.1.0: ABORT handling, latches,
recovery, flight-state cache, watchdog, CAN link and TX queue (the CAN code
is planned as a separate generic target with no mission names).

## Using it in a board

After SEDSnet is fetched (the board's `cmake/sedsnet_fetch.cmake`, which makes
`sedsnet::sedsnet`), in the board's `CMakeLists.txt`:

```cmake
include(FetchContent)
FetchContent_Declare(seds_corelib GIT_REPOSITORY https://github.com/University-at-Buffalo-SEDS/seds-corelib.git
                     GIT_TAG <commit>  # v0.1.0
                     SOURCE_DIR ${CMAKE_SOURCE_DIR}/.deps/seds-corelib-<commit>)
set(SEDS_CORE_WITH_PERSIST OFF)    # module options as needed
FetchContent_MakeAvailable(seds_corelib)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE seds::corelib)
```

`cmake/seds_corelib_fetch.cmake.example` is the same with the pinned-cache
check the boards use for LaunchCore. `FETCHCONTENT_SOURCE_DIR_SEDS_CORELIB`
points at a local checkout while developing. `SEDS_CORELIB_SEDSNET_TARGET`
names a different SEDSnet target.

In the board's C code (`examples/minimal_board/board_corelib.c` is a complete
example):

```c
#include "sedsnet_config.h"          /* the board's SEDS_DT_* IDs */
#include <seds/corelib.h>

seds_core_port_t port = { .router_lock = lock, .router_unlock = unlock, .log_sink = uart_write };
seds_core_config_t cfg = SEDS_CORE_CONFIG_FROM_SCHEMA;
if (seds_core_init(&port, &cfg) != SEDS_CORE_OK) { /* fail loudly: ABORT is not urgent */ }
/* after seds_router_new(): */
seds_core_set_router(router);
```

`seds_core_init()` declares ABORT, FLIGHT_COMMAND, VALVE_COMMAND and
ACTUATOR_COMMAND urgent and switches delta batching off. It checks every
SEDSnet result: an unknown type or a full urgent table is an error, written to
the port's `log_sink` and kept in `seds_core_last_failure()` for the health
report. A board without one of those types fills `cfg.safety` itself
(`SEDS_CORE_SAFETY_TYPES(...)`, 0 for a type it does not have).

### Why the declaration is mandatory

SEDSnet 11.1 drops its rules keyed on the type names `ABORT` and `*_COMMAND`.
From then on only the urgent table keeps an ABORT from being completed by
`seds_router_complete_reliable()`, retired from its owed list by
`seds_router_forget_peer()` or a silent owner, and from waiting in a delta
batch. Every board, H7-Prototype included, calls
`seds_core_declare_safety_types()` (through `seds_core_init()`).

SEDSnet has no per-type batch wait (not in 11.0.0, nor in the 11.1 branches):
urgent types are always exempt from batching, and
`seds_core_tuning_no_batch()` sets `batch_max_delay_ms = 0` for everything
else, as the boards do now. Nothing in CoreLib depends on the SEDSnet
version beyond the 11.0 C header.

## The port

Every member is optional; a call that needs a missing one returns
`SEDS_CORE_ERR_NOT_READY` (it never guesses):

| member | used by |
|---|---|
| `now_ms`, `now_us` | `seds_core_now_ms()` |
| `router_lock`, `router_unlock` (must allow the owner to re-take it) | LOG, ROUTER |
| `crit_enter`, `crit_exit` | the failure record |
| `retained_read`, `retained_write` | reserved (later latch helpers) |
| `persist_get`, `persist_set` | PERSIST |
| `watchdog_refresh` | reserved (later watchdog module) |
| `log_sink` | failure reports, `seds_core_print_error()` |

## Building and testing

```
./build.py test                  # gcc and clang, ASan + UBSan, and the SEDSnet integration test
./build.py test --no-integration # without cargo
./build.py test --sedsnet-dir ../SEDSnet
./build.py size                  # per-module sizes for thumbv7em (arm-none-eabi-gcc -Os)
```

The unit tests run against a recording fake of SEDSnet and a fake port. The
integration test builds the real SEDSnet host library (`.deps/`, pinned by
`SEDS_CORELIB_SEDSNET_GIT_TAG`) and shows that a declared type is never
completed, never retired by forgetting the peer and never batched, while an
undeclared type of the same shape is. Its second part uses the real `ABORT`
name and is reported as skipped while SEDSnet still protects that name itself
(before 11.1).

GitHub Actions are off in the University-at-Buffalo-SEDS organisation: the
release gate is a local `./build.py test` on Linux and on macOS.

## Moving a board to CoreLib

[docs/migration.md](docs/migration.md): what each board replaces, the
`tests/corelib_src.py` helper for the board tests that cut functions out of
`Core/Src`, and the drift to settle on the way.
