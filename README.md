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

## Modules (v0.1.1)

| module | option | what | replaces on the boards |
|---|---|---|---|
| SAFETY | always | `seds_core_declare_safety_types()`, `seds_core_tuning_no_batch()`; works without `seds_core_init()` | the two unchecked `(void)seds_dtype_set_scheduling_class()` lines and the tuning block |
| STAMP | `SEDS_CORE_WITH_STAMP` | 48-bit network stamp key, invalid = 0 (header only) | `network_stamp.h`, `board_stamp.h` |
| CRC32 | `SEDS_CORE_WITH_CRC32` | SEDSnet frame CRC-32, self-tested hardware path (board function by pointer or by name) | `board_crc32.c` (all but the register access) |
| LOG | `SEDS_CORE_WITH_LOG` | formatted error strings; the length sent is the length kept | `log_error_*`, `print_telemetry_error` |
| PERSIST | `SEDS_CORE_WITH_PERSIST` | small record as two copies with sequence and CRC | new (for settings such as underglow, buzzer) |
| HEALTH | `SEDS_CORE_WITH_HEALTH` | shared BOARD_HEALTH words, die temperature convert/pack (header only) | `board_temperature_math.h`, the first words of `board_health.c` |
| ROUTER | `SEDS_CORE_WITH_ROUTER` | locked SEDSnet wrappers, queue pumps, time sync setup, local Unix time | the identical wrappers in `telemetry.c` |

All modules are on by default. SAFETY, CRC32, STAMP and HEALTH work without
`seds_core_init()` and then link none of the core. LOG and ROUTER use the port
given to `seds_core_init()`, or, with `SEDS_CORE_PORT_HEADER`, the board's
router, lock and UART bound at build time with no init or port code linked.
PERSIST always uses the port.

Size options (CMake; a board may also set them as normal variables before
`FetchContent_MakeAvailable()`, CMake 3.21 or later):

| option | default | effect |
|---|---|---|
| `SEDS_CORE_FAIL_REPORT` | ON on the host, OFF when cross-compiling | ON: failures kept in `seds_core_last_failure()` and written as text lines to `log_sink`. OFF: the returned status is all (and `seds_core_safety_failed_type()`); `seds_core_last_failure()` is not declared |
| `SEDS_CORE_TIMESYNC_ROLE` | `config` | `consumer` or `source` fixes the role at build time, so the other role's code (the date code, for a consumer) drops out, as the boards' compile-time `TELEMETRY_TIMESYNC_MASTER_PRIO` does; `config` takes it from `cfg.timesync` |
| `SEDS_CORE_CRC32_HW_FN` | empty | the board's CRC routine by name: called directly, no pointer; `seds_core_crc32_install()` ignores its argument |
| `SEDS_CORE_PORT_HEADER` | empty | a board header that binds LOG and ROUTER to the board at build time: `SEDS_CORE_PORT_ROUTER()` (required; the board's lazy router getter, lock held), `SEDS_CORE_PORT_ROUTER_IF_MADE()`, `SEDS_CORE_PORT_LOCK()` / `SEDS_CORE_PORT_UNLOCK()`, `SEDS_CORE_PORT_SINK(text, len)`, `SEDS_CORE_LOG_ERROR_TYPE`, `SEDS_CORE_PORT_TIMESYNC` (see `src/internal.h`). Then `seds_core_init()` is not needed for them |
| `SEDS_CORE_CRC32_HW_HEADER` | empty | with `_FN`: a board header that defines the routine (may be `static inline`) and optionally `SEDS_CORE_CRC32_HW_SETUP()` (clock and polynomial), run by `seds_core_crc32_install()` |
| `SEDS_CORE_LOG_USE_BYTES` | OFF | LOG sends with `seds_router_log_bytes_ex` (as the FC does) instead of `log_string_ex` |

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
                     GIT_TAG <commit>  # v0.1.1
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

SEDS_CORE_SAFETY_TABLE(k_safety, SEDS_DT_ABORT, SEDS_DT_FLIGHT_COMMAND,
                       SEDS_DT_VALVE_COMMAND, SEDS_DT_ACTUATOR_COMMAND);

seds_core_port_t port = { .router_lock = lock, .router_unlock = unlock, .log_sink = uart_write };
seds_core_config_t cfg = SEDS_CORE_CONFIG_FROM_SCHEMA(k_safety);
if (seds_core_init(&port, &cfg) != SEDS_CORE_OK) { /* fail loudly: ABORT is not urgent */ }
/* after seds_router_new(): */
seds_core_set_router(router);
```

LOG sends the configured error string type, any ID including 0: the
defaults (`SEDS_CORE_CONFIG_DEFAULT`, `SEDS_CORE_CONFIG_FROM_SCHEMA`) use
SEDSnet's built-in `SEDS_DT_TELEMETRY_ERROR`, which is type 0 and which boards
do not redefine. `cfg.log_enabled = false` switches LOG off (calls return
`SEDS_BAD_ARG`). With `SEDS_CORE_PORT_HEADER` the board's header names the
type (`#define SEDS_CORE_LOG_ERROR_TYPE SEDS_DT_TELEMETRY_ERROR`).

A board that binds LOG at build time (`SEDS_CORE_PORT_HEADER`, the pilot
set SAFETY + LOG + STAMP + HEALTH) or takes only SAFETY needs no port and no
init:

```c
if (seds_core_declare_safety_types(&k_safety) != SEDS_CORE_OK) { /* stop; seds_core_safety_failed_type() */ }
(void)seds_core_tuning_no_batch(true);
```

`seds_core_init()` declares the table's types urgent (ABORT first, at most 8;
a `SEDS_CORE_SAFETY_NONE` (0) entry is skipped: 0 is SEDSnet's built-in
`SEDS_DT_TELEMETRY_ERROR`, which is never a safety type, so the skip can never
hide one; a type ID of 0 means nothing special anywhere else in corelib) and switches delta batching off. It checks every type
before declaring any and checks every SEDSnet result: an unknown type or a
full urgent table is an error. With `SEDS_CORE_FAIL_REPORT` it is also written
to the port's `log_sink` and kept in `seds_core_last_failure()` for the health
report.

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
| `crit_enter`, `crit_exit` | the failure record (`SEDS_CORE_FAIL_REPORT`) |
| `retained_read`, `retained_write` | reserved (later latch helpers) |
| `persist_get`, `persist_set` | PERSIST |
| `watchdog_refresh` | reserved (later watchdog module) |
| `log_sink` | failure reports (`SEDS_CORE_FAIL_REPORT`), `seds_core_print_error()` |

## Building and testing

```
./build.py test                  # gcc and clang, ASan + UBSan, and the SEDSnet integration test
./build.py test --no-integration # without cargo
./build.py test --sedsnet-dir ../SEDSnet
./build.py size                  # linked sizes per module and combination, thumbv7em (arm-none-eabi-gcc -Os)
./build.py size --board-crc32 <board>/Core/Src/board_crc32.c   # with a board's file as the CRC baseline
```

The unit tests run against a recording fake of SEDSnet and a fake port, in
four builds of the library: the defaults, every size option (no failure
reports, bytes logging, fixed consumer, direct CRC through a header), a
fixed time source with the direct CRC by name, and LOG and ROUTER bound at
build time through a port header. The FetchContent consumer test sets the
options the way a time-consumer board would (port header included, no
init). The
integration test builds the real SEDSnet host library (`.deps/`, pinned by
`SEDS_CORELIB_SEDSNET_GIT_TAG`) and shows that a declared type is never
completed, never retired by forgetting the peer and never batched, while an
undeclared type of the same shape is. Its second part uses the real `ABORT`
name and is reported as skipped while SEDSnet still protects that name itself
(before 11.1).

`./build.py test` sets `ASAN_OPTIONS=detect_leaks=1:abort_on_error=0` on Linux
and `detect_leaks=0` on macOS (Apple clang's ASan has no leak checker and
stops every test when asked for one); `ASAN_OPTIONS` / `UBSAN_OPTIONS` already
in the environment are kept.

GitHub Actions are off in the University-at-Buffalo-SEDS organisation: the
release gate is a local `./build.py test` on Linux and on macOS.

## Moving a board to CoreLib

[docs/migration.md](docs/migration.md): what each board replaces, the
`tests/corelib_src.py` helper for the board tests that cut functions out of
`Core/Src`, and the drift to settle on the way.
