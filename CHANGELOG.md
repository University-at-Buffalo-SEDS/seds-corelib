# Changelog

## 0.1.0

First version: the plumbing that is identical (or nearly) on every SEDS
board, from the 2026-12-29 survey. No ABORT decision logic.

- `seds_core_init()` with one port struct (optional function pointers) and
  one configuration with defaults; `SEDS_CORE_CONFIG_FROM_SCHEMA` takes the
  type IDs from the board's generated `sedsnet_config.h`. Single include
  `<seds/corelib.h>`; C11, static state, no heap.
- SAFETY: `seds_core_declare_safety_types()` declares ABORT, FLIGHT_COMMAND,
  VALVE_COMMAND and ACTUATOR_COMMAND (plus extra types) urgent. It checks
  every type first and every SEDSnet result: an unknown type, a missing
  ABORT, too many types or a full urgent table is an error, written to the
  port's log sink and kept in `seds_core_last_failure()`. Required for every
  board before SEDSnet 11.1 drops its name-based ABORT rules.
  `seds_core_tuning_no_batch()` switches delta batching (and optionally
  payload compression) off by read-modify-write of the runtime tuning.
- STAMP: the 48-bit network stamp key, invalid = 0 (header only), and a
  migration helper for ValveBoard26's 47-bit marks.
- CRC32: SEDSnet's frame CRC-32 with a self-tested hardware path supplied by
  the board, under a try-lock (software when busy).
- LOG: formatted error strings; the length sent is the length kept (six
  boards sent the untruncated length and read past their buffer).
- PERSIST: a small record kept as two copies with sequence number and CRC.
- HEALTH: the shared BOARD_HEALTH words and the die temperature
  conversion and packing (header only).
- ROUTER: the locked SEDSnet wrappers, queue pumps, time sync set-up and
  local Unix time. The date conversion handles 29 February (the boards'
  copy produced "March 0").
- Tests: host unit tests against a recording SEDSnet fake with ASan and
  UBSan, gcc and clang; an integration test against the real SEDSnet host
  library (declared types are never completed, never retired by forgetting
  the peer and never batched; undeclared types of the same shape are); a
  FetchContent consumer test; `./build.py test` and `./build.py size`.
- docs/migration.md: what each board replaces, the board-test helper, the
  drift to settle, per-module sizes.
