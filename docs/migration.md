# Moving a board to CoreLib

How each board takes CoreLib v0.1.1 without changing what it does, how its
tests keep passing, and the drift between boards to settle on the way. Board
facts are from the 2026-12-29 survey of every board's `origin/dev`.

Rules for every move:

1. **Move, then change.** A move keeps the behaviour: same results, same
   frames. Each behaviour change (a drift fix below) is its own commit.
2. **Keep the board's names while its tests use them.** Thin wrappers or
   macros in the board (`log_error_asynchronous()` calling
   `seds_core_log_error_v()`, `#define network_stamp_key seds_core_stamp_key`)
   until a later clean-up.
3. **Measure.** `arm-none-eabi-size` of the board image before and after.
   FlightComputer26 takes only modules whose size delta is 0 or less (it has
   1.3 to 7 KB free), and never at the cost of speed.
4. **ABORT and Launch.** Anything marked *Rylan's yes* below waits for it,
   item by item.

## What each board replaces

Common to all seven (AB, DAQ, FC, GW, PB, RF, VB):

| board code | CoreLib | notes |
|---|---|---|
| `(void)seds_dtype_set_scheduling_class(SEDS_DT_ABORT, -1)` and `(SEDS_DT_FLIGHT_COMMAND, -1)` in `telemetry_configure_timesync_locked()` | `seds_core_init()` (or `seds_core_declare_safety_types()`) | **Rylan's yes, per board.** Adds VALVE_COMMAND and ACTUATOR_COMMAND to the urgent table (4 of its 8 slots) and fails loudly instead of ignoring a refusal. Lands with the board's SEDSnet 11.1 bump, in the same commit. |
| the tuning block in `init_telemetry_router()` (`payload_compress_threshold = SIZE_MAX`, `batch_max_delay_ms = 0`) | `seds_core_tuning_no_batch(true)` (by `seds_core_init()`) | the board keeps its own `reliable_retransmit_ms` / `reliable_max_retries` lines: read-modify-write composes |
| `board_crc32.c` (software path, try-lock, self-test, install) | CRC32: `SEDS_CORE_CRC32_HW_FN=board_crc32_hw` + `SEDS_CORE_CRC32_HW_HEADER` (the routine static inline, `SEDS_CORE_CRC32_HW_SETUP()` for clock and polynomial), then `seds_core_crc32_install(NULL)` | the board keeps only the register routine and set-up, in the header; `g_board_crc32_state` becomes `seds_core_crc32_state()`. 472 bytes against 496 |
| `network_stamp.h` / `board_stamp.h` | STAMP: `seds_core_stamp_key()`, `SEDS_CORE_STAMP_OF()` | 48-bit layout, invalid = 0. Identical for FC/PB/RF; see the drift list for AB/DAQ/GW/VB |
| `board_temperature_math.h` | HEALTH: `seds_core_temperature_convert()`, `seds_core_temperature_pack()` | identical on all seven |
| the first five words of `board_health_poll()`, the TLSF words | HEALTH: `seds_core_health_begin()`, `seds_core_health_put_tlsf()` | word 6, the board flags and words 13..22 stay in the board |
| `log_error_impl_locked()`, `log_error_{a,}synchronous()` (+ the misspelled aliases), `print_telemetry_error()` | LOG: `seds_core_log_error[_v]()`, `seds_core_print_error()`, built with `SEDS_CORE_PORT_HEADER` (a board header binding its router getter, `telemetry_router_enter/leave`, its UART write and `SEDS_DT_TELEMETRY_ERROR`) | fixes the over-read on six boards (drift 2); no `seds_core_init()` needed. Needs v0.1.1: 0.1.0 refused type 0, which is `SEDS_DT_TELEMETRY_ERROR`, and sent nothing |
| `log_telemetry_{a,}synchronous()`, `log_telemetry_string_asynchronous()`, `dispatch_tx_queue[_timeout]()`, `process_rx_queue[_timeout]()` | ROUTER: `seds_core_log_typed()`, `seds_core_log_string()`, `seds_core_dispatch_tx[_timeout]()`, `seds_core_process_rx[_timeout]()` | the board's `init_telemetry_router()` becomes `cfg.router_init` (it calls `seds_core_set_router()`) |
| `telemetry_unix_ms()`, `telemetry_set_unix_time_ms()`, `telemetry_unix_ms_to_utc()`, `telemetry_apply_local_unix_time_locked()`, the `seds_router_configure_timesync()` call | ROUTER: `seds_core_unix_ms()`, `seds_core_set_unix_time_ms()`, `seds_core_configure_timesync_locked()` | constants -1 / 100 / 5000 / 2000 / 2000 are `SEDS_CORE_TIMESYNC_DEFAULT`; a consumer builds with `SEDS_CORE_TIMESYNC_ROLE=consumer` (as its compile-time `TELEMETRY_TIMESYNC_MASTER_PRIO`), a source with `source`; fixes 29 February (below) |
| `telemetry_router_enter()` / `leave()` | the port's `router_lock` / `router_unlock` | the board keeps its ThreadX mutex and its owner tracking (GW/RF) behind the port |

Per board, beyond that:

- **PowerBoard26** (pilot, as proposed): everything in the table, first the
  pilot set SAFETY + LOG + STAMP + HEALTH with `SEDS_CORE_PORT_HEADER` (a
  header binding its router getter, `telemetry_router_enter/leave`, its UART
  write and `SEDS_DT_TELEMETRY_ERROR`) and no `seds_core_init()`. Small
  settings (underglow) may move to PERSIST later; its current
  `persistent_store` records are not replaced in v0.1.0.
- **gateway-board26, DAQ-Board, RFBoard26**: the table. RF has the time-step
  policy and GPS time: those stay. RF is a time source when GPS has time:
  set `cfg.timesync.master_priority` and call `seds_core_set_unix_time_ms()`.
- **FlightComputer26**: STAMP, HEALTH (header only, no size change), LOG
  (FC already had the fix; with the CMake option `SEDS_CORE_LOG_USE_BYTES=ON`
  LOG sends with `seds_router_log_bytes_ex`, as the FC does now), then CRC32 and
  ROUTER only where the measured delta is 0 or less. SAFETY: Rylan's yes,
  measured (see sizes). The manual Stop / A25 code is not touched.
- **ValveBoard26, ActuatorBoard26**: last. Every item that touches the
  ABORT / Launch path needs Rylan's yes: SAFETY, the STAMP layout on VB.
  `launch_exchange` and the latches stay in the boards.
- **H7-Prototype**: SAFETY only, when it bumps to SEDSnet 11.1. It declares
  nothing today, so after 11.1 its ABORT would lose every protection.

## Board tests: `tests/corelib_src.py`

51 to 136 test files per board compile functions cut out of `Core/Src/*.c`
by their signature. When a function moves to CoreLib, only the path those
tests read changes. Each board gets one helper:

```python
# tests/corelib_src.py
"""Where CoreLib's sources are for this board build: the pinned checkout in
.deps/seds-corelib-<commit> (cmake/seds_corelib_fetch.cmake), or
FETCHCONTENT_SOURCE_DIR_SEDS_CORELIB / SEDS_CORELIB_DIR while developing."""
import os, re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

def corelib_dir() -> Path:
    for var in ("SEDS_CORELIB_DIR", "FETCHCONTENT_SOURCE_DIR_SEDS_CORELIB"):
        if os.environ.get(var):
            return Path(os.environ[var])
    pin = re.search(r'SEDS_CORELIB_GIT_COMMIT "([0-9a-f]{40})"',
                    (ROOT / "cmake" / "seds_corelib_fetch.cmake").read_text()).group(1)
    return ROOT / ".deps" / f"seds-corelib-{pin}"

def corelib_src(name: str) -> Path:      # corelib_src("log.c")
    return corelib_dir() / "src" / name

def corelib_include() -> Path:           # for -I in the test's cc call
    return corelib_dir() / "include"
```

A test that read `ROOT / "Core/Src/telemetry.c"` for `log_error_impl_locked`
now reads `corelib_src("log.c")` for `seds_core_log_error_locked_v`; its diff
shows only that. Tests that only checked a copy of CoreLib code (the 19 test
files that are byte-identical in five or more boards, e.g.
`test_board_crc32`) are dropped from the board: CoreLib's own tests cover the
code, and the board keeps a short wiring test (the port is filled,
`seds_core_init()` is called before the router, a failure stops start-up).
A board's suite must show the same pass and skip counts before and after a
move, minus the dropped copies.

## Drift to settle during migration

Each item is a behaviour change: its own commit, with the board's tests.

1. **`GPS_DATA` priority** is 255 on RF and 0 on every other board, for the
   same type ID. Pick one in the schema (and in the GS schema) before RF
   moves.
2. **Health word 6** means "watchdog mask | service faults << 16 |
   time-sync health << 24" on PB, "missing mask | service faults << 16 |
   health << 24" on RF, and the missing mask alone elsewhere. HEALTH leaves
   word 6 to the board until the GS reads one layout; then it moves.
3. **Commissioning drift.** RF and FC lack the stale-refusal hold release
   (`persistent_store_release_unused_commission_hold`) that DAQ/GW/PB have:
   a refused stale request can leave them commissioning-held until reset.
   DAQ and GW lack the "another station already owns this epoch: STALE"
   answer that FC/PB/RF have. Not in v0.1.0 (RECOVERY comes later); fix in
   the boards or when RECOVERY lands.
4. **Flight-state cache.** The GET backoff (500 ms rising to 4 s) exists on
   FC/PB/RF only (AB/VB/DAQ/GW poll at 2 Hz without limit); the Abort-push
   retry window on PB/FC only; writes held while Aborted on DAQ/GW/PB/RF
   only. ABORT path: Rylan's yes before the cache moves.
5. **Epoch restore at init.** A failed restore from the recovery floor makes
   DAQ and GW fail `init_telemetry_router()` completely (no telemetry at
   all); AB/VB/FC/PB/RF ignore it. Choose one policy (CoreLib's ROUTER will
   offer both when router construction moves; not in v0.1.0).
6. **FC watchdog without telemetry.** The FC requires NETWORK progress even
   in builds without telemetry, so such a build would starve its watchdog;
   the other boards mask it out. Fix in the FC (or in the later WATCHDOG
   module).
7. **VB stamp layout (ABORT / Launch path, needs Rylan's yes).** VB's
   `network_stamp.h` puts the epoch at bit 47 (47-bit ms) and uses
   `UINT64_MAX` for an out-of-range stamp; CoreLib uses bit 48 and 0. VB's
   persisted marks (replay floor, command cutoff, accepted Launch owner,
   recovery request sources) must be converted once when VB moves:
   `seds_core_stamp_from_vb47()` does the arithmetic, the record version
   tells old from new. `launch_link.c`'s `wire_stamp` conversion then goes.
   AB/DAQ/GW use the 48-bit layout but `UINT64_MAX` for out of range; their
   code must not compare against `UINT64_MAX` after the move (DAQ also
   refuses `ms >= 2^48 - 1`, one value early).
8. **29 February.** `telemetry_unix_ms_to_utc()`, identical on all seven,
   turns 29 February into "March 0" (day 0, not a date), so a time source
   handing its local time to the router on that day hands it a wrong date.
   CoreLib's `seds_core_unix_ms_to_utc()` is correct (tested for 2028-02-29).
   Only boards that set a local time (time sources) see the difference; a
   board that stays on its own copy until it moves should take the same fix.
9. **H7-Prototype declares no urgent types** (above). Its
   `H7_LED/DAC/CAPTURE_COMMAND` (priority 120) would also become batchable
   after 11.1 if batching were on; it is off at build.

## Sizes

`./build.py size --board-crc32 <PB>/Core/Src/board_crc32.c` (arm-none-eabi-gcc
14.3.1, `-Os -mthumb -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard
-ffunction-sections -fdata-sections`, linked with `--gc-sections`, no LTO,
the cross-build defaults: `SEDS_CORE_FAIL_REPORT=OFF`). Each row is an image
that links all CoreLib sources and calls every public function of the row's
modules; the figure is the bytes of CoreLib's own sections kept in it, read
from the linker map (.rodata counted as flash). So a row is exactly what a
board using those modules pays, including any core code they pull in. The
board figures are the same functions cut out of PowerBoard26's `origin/dev`
(f9f05a8) and built with the same flags. Bytes of flash, bss in brackets,
.data 0 everywhere.

| row (modules) | CoreLib | board code it replaces |
|---|---|---|
| **only SAFETY** (no `seds_core_init`, no port) | 192 [5] | 60 (two unchecked declarations + the tuning block). +132 is the checked loop: every type checked before any is declared, every SEDSnet result checked, the failed type kept |
| core (`seds_core_init` + port, declares SAFETY, sets the tuning) | 364 [101] | 60. Over SAFETY: 172 for init, port copy, router set/lock |
| core with `SEDS_CORE_FAIL_REPORT=ON` (host default) | 1291 [121] | the record and the text lines (formatting + texts) |
| STAMP, HEALTH | 0 (inline) | 0 (the same inline code) |
| CRC32, pointer install | 364 [9] + board routine 128 = 492 | `board_crc32.c` 496 [2] |
| CRC32, `SEDS_CORE_CRC32_HW_FN` (direct call) | 348 [5] + board routine 128 = 476 | 496 [2] |
| CRC32, `_FN` + `SEDS_CORE_CRC32_HW_HEADER` (routine and set-up static inline) | 472 [5], routine included | 496 [2] |
| LOG (+ core) | 392 over core; 756 [101] with it | 404 (`log_error_impl[_locked]`, both public wrappers, `print_telemetry_error`) |
| ROUTER, `SEDS_CORE_TIMESYNC_ROLE=consumer` (+ core) | 528 over core; 892 [101] with it | 630 for the same functions on PB (compile-time consumer) |
| ROUTER, role from the configuration | 608 [13] over core | (no board does this) |
| ROUTER, `SEDS_CORE_TIMESYNC_ROLE=source`, sets local time | 984 [13] over core (64-bit division helpers included, which the boards link already) | the time source's copy (FC/GW) |
| PERSIST (+ core) | 748 over core, with its software CRC | nothing identical (new) |
| LOG, `SEDS_CORE_PORT_HEADER` (no init) | 290 | 404 |
| ROUTER consumer, `SEDS_CORE_PORT_HEADER` (no init) | 480 | 630 |
| pilot with the port at run time (`seds_core_init`) | 756 [101] | 464 |
| **pilot: SAFETY + LOG + STAMP + HEALTH, LOG bound with `SEDS_CORE_PORT_HEADER`** | 482 [5] | 464 (60 + 404; STAMP and HEALTH inline on both sides). Target 464 + 132 = 596 |

The CRC32 self-test keeps the check value and the hardware-against-software
sweep (every alignment, lengths 0 to 12, a different seed each); the boards'
separate split-call test and software check value are covered by the seeded
sweep and are left out. The +20 bytes a gate costs (the unit stays off the
fast path until a self-test passes, also for a direct caller of
`seds_core_crc32()`; `board_crc32()` uses it from boot) are inside the
figures above.

What this means for the FC and the pilot board: SAFETY alone costs 132 bytes
more than the two unchecked lines, which is the check Rylan asked for. CRC32
(any form), LOG and the consumer ROUTER are at or below the code they
replace. With the port bound at build time (`SEDS_CORE_PORT_HEADER`) no init
or port code is linked, so the pilot set (SAFETY + LOG + STAMP + HEALTH) is
482 bytes against the 464 it replaces: +132 for the SAFETY checks, -114 for
LOG. The board keeps its router getter, mutex wrappers and UART write, which
it has today. `seds_core_init()` and the run-time port (172 bytes) remain for
PERSIST and for boards that prefer them. A time source pays for the leap-day
fix and the date code as it does now. LTO on a board lowers every figure;
measure in the FC image before the FC's 11.1 bump.