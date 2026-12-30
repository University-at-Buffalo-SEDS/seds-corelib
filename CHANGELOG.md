# Changelog

## 0.1.1

Fix: LOG dropped every error string on every board. 0.1.0 treated a log
type of 0 as "not configured" and returned `SEDS_BAD_ARG`, but SEDSnet's
built-in `SEDS_DT_TELEMETRY_ERROR` is type 0 (no board redefines it), so
`SEDS_CORE_CONFIG_FROM_SCHEMA` and a `SEDS_CORE_PORT_HEADER` binding to
`SEDS_DT_TELEMETRY_ERROR` both sent nothing. The example and tests hid it
with a made-up non-zero error type.

- LOG: any type ID is sent, 0 included. Whether LOG is on is now an explicit
  `bool log_enabled` in `seds_core_config_t` (in the padding before
  `log_error_type`: same size). `SEDS_CORE_CONFIG_DEFAULT` and
  `SEDS_CORE_CONFIG_FROM_SCHEMA` turn it on with `SEDS_DT_TELEMETRY_ERROR`;
  an all-zero configuration (and the state before `seds_core_init()`) keeps
  it off. With `SEDS_CORE_PORT_HEADER` LOG has no switch: the header's
  `SEDS_CORE_LOG_ERROR_TYPE` is sent as given. A board that fills
  `seds_core_config_t` positionally by hand (not through the macros) must
  add the new field.
- SAFETY: the "0 entry is skipped" rule is now explicit: `SEDS_CORE_SAFETY_NONE`
  (0) is skipped and `ids[0] == SEDS_CORE_SAFETY_NONE` means no ABORT. A
  static assertion ties it to `SEDS_DT_TELEMETRY_ERROR`, the error string
  type, which is never a safety type, so the skip cannot hide one. It is the
  only place corelib gives type 0 a meaning; the failure record's
  `type == 0` ("none") can never stand for a real type for the same reason.
- Tests and example use SEDSnet's real type 0 (the test stub now declares
  `SEDS_DT_TELEMETRY_ERROR = 0` as `sedsnet.h` does; the example's
  `sedsnet_config.h` no longer defines it; the consumer test and the size
  report bind `SEDS_CORE_LOG_ERROR_TYPE` to it). New: unit test that type 0
  sends (and another type is sent as given), with every build of the unit
  library including the build-time bound one; `log_enabled` false and an
  all-zero configuration send nothing; the integration test logs through a
  real SEDSnet router and checks the string reaches a local
  `SEDS_EP_TELEMETRY_ERROR` handler with type 0; SAFETY checks type 0 never
  becomes urgent.
- Sizes unchanged (every `./build.py size` row identical to 0.1.0).

## 0.1.0

First version: the plumbing that is identical (or nearly) on every SEDS
board, from the 2026-12-29 survey. No ABORT decision logic.

- `seds_core_init()` with one port struct (optional function pointers) and
  one configuration with defaults; `SEDS_CORE_CONFIG_FROM_SCHEMA(table)`
  takes the error type from the board's generated `sedsnet_config.h`. Single
  include `<seds/corelib.h>`; C11, static state, no heap. Only LOG, PERSIST
  and ROUTER need it; the other modules link none of the core.
- SAFETY: `seds_core_declare_safety_types()` declares a constant table of the
  board's type IDs (`SEDS_CORE_SAFETY_TABLE`, ABORT first, at most 8) urgent,
  with or without `seds_core_init()`. It checks every type first and every
  SEDSnet result: an unknown type, a missing ABORT, too many types or a full
  urgent table is an error (status, `seds_core_safety_failed_type()`, and with
  `SEDS_CORE_FAIL_REPORT` a line to the port's log sink and
  `seds_core_last_failure()`). Required for every board before SEDSnet 11.1
  drops its name-based ABORT rules.
  `seds_core_tuning_no_batch()` switches delta batching (and optionally
  payload compression) off by read-modify-write of the runtime tuning.
- STAMP: the 48-bit network stamp key, invalid = 0 (header only), and a
  migration helper for ValveBoard26's 47-bit marks.
- CRC32: SEDSnet's frame CRC-32 with a self-tested hardware path supplied by
  the board, under a try-lock (software when busy or not installed). The
  board's routine by pointer, or by name (`SEDS_CORE_CRC32_HW_FN`, optionally
  `SEDS_CORE_CRC32_HW_HEADER` with a static inline routine and set-up hook).
- LOG: formatted error strings; the length sent is the length kept (six
  boards sent the untruncated length and read past their buffer).
- PERSIST: a small record kept as two copies with sequence number and CRC.
- HEALTH: the shared BOARD_HEALTH words and the die temperature
  conversion and packing (header only).
- ROUTER: the locked SEDSnet wrappers, queue pumps, time sync set-up and
  local Unix time. The date conversion handles 29 February (the boards'
  copy produced "March 0"). `SEDS_CORE_TIMESYNC_ROLE` fixes the role at
  build time so a consumer links no date code.
- Size options: `SEDS_CORE_FAIL_REPORT` (OFF by default when
  cross-compiling), `SEDS_CORE_TIMESYNC_ROLE`, `SEDS_CORE_PORT_HEADER` (LOG
  and ROUTER bound to the board's router, lock and UART at build time, no
  init or port code), `SEDS_CORE_CRC32_HW_FN`, `SEDS_CORE_CRC32_HW_HEADER`,
  `SEDS_CORE_LOG_USE_BYTES`. Each module costs no more than the board code it
  replaces except SAFETY's checks (+132 bytes); the pilot set SAFETY + LOG +
  STAMP + HEALTH is 482 bytes against 464 (docs/migration.md).
- Tests: host unit tests against a recording SEDSnet fake with ASan and
  UBSan, gcc and clang; an integration test against the real SEDSnet host
  library (declared types are never completed, never retired by forgetting
  the peer and never batched; undeclared types of the same shape are); a
  FetchContent consumer test with a board's size options; the size-option
  builds are tested too; `./build.py test` and `./build.py size` (linked
  sizes per module and combination, read from the linker map). On macOS the
  tests run without LeakSanitizer, which Apple clang lacks.
- docs/migration.md: what each board replaces, the board-test helper, the
  drift to settle, per-module sizes.
