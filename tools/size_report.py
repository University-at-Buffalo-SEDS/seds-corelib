#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
"""Linked flash and RAM of seds-corelib for thumbv7em (Cortex-M4F), built
like the boards: arm-none-eabi-gcc -Os -mthumb -mcpu=cortex-m4 -mfpu=fpv4-sp-d16
-mfloat-abi=hard -ffunction-sections -fdata-sections, linked with
--gc-sections (no LTO; LTO only lowers the figures).

Every row is a small image that links ALL library sources and calls every
public function of the row's modules; the figure is what it adds over an
empty image (SEDSnet calls go to empty stubs present in both). So a row shows
exactly what a board using those modules pays, including any core code the
modules pull in.

  alone      bytes over an empty image;
  over core  bytes over the "core" row (seds_core_init with a port), for the
             modules that need the port (LOG, PERSIST, ROUTER).

Header-only modules (STAMP, HEALTH) are measured as the static inline
functions instantiated in a test unit. CRC32 rows include the board's own
register routine (the code the board keeps), so they compare like for like
with a whole board_crc32.c; --board-crc32 measures one of those too.
"""
from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCES = ["core.c", "report.c", "safety.c", "crc32.c", "log.c", "persist.c", "router.c"]
ALL_MODULES = ["SEDS_CORE_WITH_STAMP=1", "SEDS_CORE_WITH_CRC32=1", "SEDS_CORE_WITH_LOG=1",
               "SEDS_CORE_WITH_PERSIST=1", "SEDS_CORE_WITH_HEALTH=1", "SEDS_CORE_WITH_ROUTER=1"]
FLAGS = ["-std=c11", "-Os", "-mthumb", "-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard",
         "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra", "-Werror",
         f"-I{ROOT / 'include'}", f"-I{ROOT / 'tests' / 'stub'}"]

USE = {
    "safety": """
        static const uint32_t ids[] = {1, 2, 3, 4}; static const seds_core_safety_types_t t = {ids, 4};
        (void)seds_core_declare_safety_types(&t); (void)seds_core_tuning_no_batch(true);""",
    "core": """
        static seds_core_port_t p; seds_core_config_t c = SEDS_CORE_CONFIG_DEFAULT;
        static const uint32_t ids[] = {1, 2, 3, 4}; c.safety = (seds_core_safety_types_t){ids, 4};
        (void)seds_core_init(&p, &c);
        seds_core_set_router(0); (void)seds_core_router_enter(); (void)seds_core_router_leave();""",
    "report": """
        sink = (uint64_t)seds_core_last_failure().count;""",
    "stamp": """
        volatile uint64_t k = seds_core_stamp_key((uint16_t)sink, sink);
        sink = seds_core_stamp_ms(k) + seds_core_stamp_epoch(k);""",
    "health": """
        uint32_t w[24]; int16_t t = 0; seds_core_health_begin(w, sink, 1000);
        seds_core_health_put_tlsf(w, 1, 2, 3, 4);
        (void)seds_core_temperature_convert((uint32_t)sink, 1, 2, 3, 4, 30, 130, &t);
        w[1] |= seds_core_temperature_pack(t, (uint32_t)sink); sink = w[1] + w[3];""",
    "crc32": """
        board_crc32_init(); sink = (seds_core_crc32_install(board_crc32_hw) == SEDS_CORE_OK) + seds_core_crc32(0, 0, 0);""",
    "crc32-direct": """
        board_crc32_init(); sink = (seds_core_crc32_install(0) == SEDS_CORE_OK) + seds_core_crc32(0, 0, 0);""",
    "crc32-header": """
        sink = (seds_core_crc32_install(0) == SEDS_CORE_OK) + seds_core_crc32(0, 0, 0);""",
    "log": """
        (void)seds_core_log_error(true, "x %d", 1); (void)seds_core_print_error(-1);""",
    "persist": """
        static const seds_core_record_t r = {1, 2, 1, 4}; uint32_t v = 0;
        (void)seds_core_record_store(&r, &v); (void)seds_core_record_load(&r, &v, 0);""",
    "router": """
        uint32_t u = 0;
        (void)seds_core_log_typed(1, &u, 1, 4, false); (void)seds_core_log_string(1, "a", false);
        (void)seds_core_dispatch_tx(); (void)seds_core_process_rx();
        (void)seds_core_dispatch_tx_timeout(1); (void)seds_core_process_rx_timeout(1);
        (void)seds_core_configure_timesync_locked(0); sink = seds_core_unix_ms();""",
    "router-source": """
        uint32_t u = 0;
        (void)seds_core_log_typed(1, &u, 1, 4, false); (void)seds_core_log_string(1, "a", false);
        (void)seds_core_dispatch_tx(); (void)seds_core_process_rx();
        (void)seds_core_dispatch_tx_timeout(1); (void)seds_core_process_rx_timeout(1);
        (void)seds_core_configure_timesync_locked(0); sink = seds_core_unix_ms();
        seds_core_set_unix_time_ms(sink);""",
}

# name: (uses, extra definitions, over core?, note)
ROWS = [
    ("safety", ["safety"], [], False, "SAFETY alone: no seds_core_init, no port"),
    ("core", ["core"], [], False, "seds_core_init + port (declares SAFETY, sets the tuning)"),
    ("core-report", ["core", "report"], ["SEDS_CORE_FAIL_REPORT=1"], False,
     "core with SEDS_CORE_FAIL_REPORT=ON (record + text lines)"),
    ("stamp", ["stamp"], [], False, "inline"),
    ("health", ["health"], [], False, "inline"),
    ("crc32", ["crc32"], [], False, "pointer install; incl. board register routine"),
    ("crc32-direct", ["crc32-direct"], ["SEDS_CORE_CRC32_HW=board_crc32_hw"], False,
     "SEDS_CORE_CRC32_HW_FN; incl. board register routine"),
    ("crc32-header", ["crc32-header"], ["SEDS_CORE_CRC32_HW=board_crc32_hw_inline",
                                        "SEDS_CORE_CRC32_HW_HEADER=\"board_crc32_inline.h\""], False,
     "+ SEDS_CORE_CRC32_HW_HEADER (routine + set-up static inline)"),
    ("log", ["core", "log"], [], True, ""),
    ("persist", ["core", "persist"], [], True, "incl. the software CRC it uses"),
    ("router", ["core", "router"], [], True, "role from config, consumer use"),
    ("router-cons", ["core", "router"], ["SEDS_CORE_TIMESYNC_ROLE=1"], True, "SEDS_CORE_TIMESYNC_ROLE=consumer"),
    ("router-src", ["core", "router-source"], ["SEDS_CORE_TIMESYNC_ROLE=2"], True,
     "SEDS_CORE_TIMESYNC_ROLE=source, sets local time"),
    ("pilot", ["core", "safety", "log", "stamp", "health"], [], False, "SAFETY+LOG+STAMP+HEALTH (with init)"),
    ("log-bound", ["log"], ["SEDS_CORE_PORT_HEADER=\"board_port.h\""], False, "LOG, SEDS_CORE_PORT_HEADER, no init"),
    ("router-bound", ["router"], ["SEDS_CORE_PORT_HEADER=\"board_port.h\"", "SEDS_CORE_TIMESYNC_ROLE=1"], False,
     "ROUTER consumer, SEDS_CORE_PORT_HEADER, no init"),
    ("pilot-bound", ["safety", "log", "stamp", "health"], ["SEDS_CORE_PORT_HEADER=\"board_port.h\""], False,
     "SAFETY+LOG+STAMP+HEALTH, LOG bound at build time, no init"),
]

# The board's own CRC register routine (what a board keeps with corelib's CRC32;
# same code as PB's board_crc32_hw + the unit set-up in board_crc32_install).
BOARD_CRC = """
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define CRC_DR (*(volatile uint32_t *)0x40023000UL)
#define CRC_DR8 (*(volatile uint8_t *)0x40023000UL)
#define CRC_CR (*(volatile uint32_t *)0x40023008UL)
#define CRC_INIT (*(volatile uint32_t *)0x40023010UL)
#define CRC_POL (*(volatile uint32_t *)0x40023014UL)
#define RCC_AHB1ENR (*(volatile uint32_t *)0x40021048UL)
static inline uint32_t rbit(uint32_t v) { uint32_t r; __asm__("rbit %0, %1" : "=r"(r) : "r"(v)); return r; }
uint32_t board_crc32_hw(uint32_t crc, const uint8_t *data, size_t len);
void board_crc32_init(void);
uint32_t board_crc32_hw(uint32_t crc, const uint8_t *data, size_t len)
{
    CRC_INIT = rbit(~crc);
    CRC_CR = 0xA1UL;
    while (len != 0U && ((uintptr_t)data & 3U) != 0U) { CRC_DR8 = *data++; --len; }
    for (; len >= 4U; len -= 4U, data += 4U) { uint32_t w; memcpy(&w, data, 4); CRC_DR = __builtin_bswap32(w); }
    while (len-- != 0U) CRC_DR8 = *data++;
    return ~CRC_DR;
}
void board_crc32_init(void) { RCC_AHB1ENR |= 1UL << 12; CRC_POL = 0x04C11DB7UL; CRC_CR = 0xA1UL; }
"""

# The same routine as a header for SEDS_CORE_CRC32_HW_HEADER.
BOARD_CRC_HEADER = (BOARD_CRC.replace("uint32_t board_crc32_hw(uint32_t crc, const uint8_t *data, size_t len);\n", "")
                    .replace("void board_crc32_init(void);\n", "")
                    .replace("uint32_t board_crc32_hw(", "static inline uint32_t board_crc32_hw_inline(")
                    .replace("void board_crc32_init(void) {", "static inline void board_crc32_setup(void) {")
                    + "#define SEDS_CORE_CRC32_HW_SETUP() board_crc32_setup()\n")

# A board's build-time port (SEDS_CORE_PORT_HEADER): its existing router
# getter, mutex wrappers and UART write, which it keeps either way.
BOARD_PORT_H = """
#include <stdbool.h>
#include <stddef.h>
#include "sedsnet.h"
SedsRouter *board_router_get_locked(void);
extern SedsRouter *g_board_router;
bool board_router_lock(void);
bool board_router_unlock(void);
void board_uart_write(const char *text, size_t len);
#define SEDS_CORE_PORT_ROUTER() board_router_get_locked()
#define SEDS_CORE_PORT_ROUTER_IF_MADE() (g_board_router)
#define SEDS_CORE_PORT_LOCK() board_router_lock()
#define SEDS_CORE_PORT_UNLOCK() board_router_unlock()
#define SEDS_CORE_PORT_SINK(text_, len_) board_uart_write((text_), (len_))
#define SEDS_CORE_LOG_ERROR_TYPE SEDS_DT_TELEMETRY_ERROR
"""
BOARD_PORT_C = """
#include "board_port.h"
SedsRouter *g_board_router;
SedsRouter *board_router_get_locked(void) { return g_board_router; }
bool board_router_lock(void) { return true; }
bool board_router_unlock(void) { return true; }
void board_uart_write(const char *text, size_t len) { (void)text; (void)len; }
"""

# A fake main.h so a board's own board_crc32.c builds for --board-crc32.
BOARD_MAIN_H = """
#include <stdint.h>
typedef struct { volatile uint32_t DR, IDR, CR, RES, INIT, POL; } CRC_TypeDef;
#define CRC ((CRC_TypeDef *)0x40023000UL)
#define CRC_CR_RESET 0x01UL
#define CRC_CR_REV_IN_0 0x20UL
#define CRC_CR_REV_OUT 0x80UL
#define CRC_CR_POLYSIZE_Pos 3U
#define __HAL_RCC_CRC_CLK_ENABLE() (*(volatile uint32_t *)0x40021048UL |= 1UL << 12)
static inline uint32_t __RBIT(uint32_t v) { uint32_t r; __asm__("rbit %0, %1" : "=r"(r) : "r"(v)); return r; }
#define __REV(v) __builtin_bswap32(v)
"""

# SEDSnet calls resolve to empty stubs so the image links; their size is
# subtracted (the "base" image has them too).
SEDSNET_STUBS = """
#include "sedsnet.h"
void seds_set_crc32_fn(SedsCrc32Fn f){(void)f;}
SedsResult seds_get_runtime_tuning_config(SedsRuntimeTuningConfig*o){(void)o;return SEDS_OK;}
SedsResult seds_set_runtime_tuning_config(const SedsRuntimeTuningConfig*c){(void)c;return SEDS_OK;}
bool seds_dtype_exists(uint32_t t){return t!=0;}
bool seds_dtype_set_scheduling_class(uint32_t t,int8_t c){return t!=0&&c<0;}
int32_t seds_error_to_string_len(const int32_t e){return e;}
int32_t seds_error_to_string(int32_t e,char*b,size_t n){(void)b;(void)n;return e;}
SedsResult seds_router_log_typed_ex(SedsRouter*r,SedsDataType t,const void*d,size_t c,size_t e,SedsElemKind k,const uint64_t*ts,int q){(void)r;(void)t;(void)d;(void)c;(void)e;(void)k;(void)ts;(void)q;return SEDS_OK;}
SedsResult seds_router_log_typed(SedsRouter*r,SedsDataType t,const void*d,size_t c,size_t e,SedsElemKind k){(void)r;(void)t;(void)d;(void)c;(void)e;(void)k;return SEDS_OK;}
SedsResult seds_router_log_queue_typed(SedsRouter*r,SedsDataType t,const void*d,size_t c,size_t e,SedsElemKind k){(void)r;(void)t;(void)d;(void)c;(void)e;(void)k;return SEDS_OK;}
SedsResult seds_router_log_string_ex(SedsRouter*r,SedsDataType t,const char*b,size_t l,const uint64_t*ts,int q){(void)r;(void)t;(void)b;(void)l;(void)ts;(void)q;return SEDS_OK;}
SedsResult seds_router_log_bytes_ex(SedsRouter*r,SedsDataType t,const uint8_t*b,size_t l,const uint64_t*ts,int q){(void)r;(void)t;(void)b;(void)l;(void)ts;(void)q;return SEDS_OK;}
SedsResult seds_router_process_tx_queue(SedsRouter*r){(void)r;return SEDS_OK;}
SedsResult seds_router_process_rx_queue(SedsRouter*r){(void)r;return SEDS_OK;}
SedsResult seds_router_process_tx_queue_with_timeout(SedsRouter*r,uint32_t t){(void)r;(void)t;return SEDS_OK;}
SedsResult seds_router_process_rx_queue_with_timeout(SedsRouter*r,uint32_t t){(void)r;(void)t;return SEDS_OK;}
SedsResult seds_router_get_network_time_ms(SedsRouter*r,uint64_t*o){(void)r;(void)o;return SEDS_ERR;}
SedsResult seds_router_set_local_network_datetime_millis(SedsRouter*r,int32_t y,uint8_t mo,uint8_t d,uint8_t h,uint8_t mi,uint8_t s,uint16_t ms){(void)r;(void)y;(void)mo;(void)d;(void)h;(void)mi;(void)s;(void)ms;return SEDS_OK;}
SedsResult seds_router_configure_timesync(SedsRouter*r,bool e,uint32_t ro,uint64_t p,uint64_t a,uint64_t b,uint64_t c){(void)r;(void)e;(void)ro;(void)p;(void)a;(void)b;(void)c;return SEDS_OK;}
int vsnprintf(char *b, unsigned int n, const char *f, __builtin_va_list a){(void)b;(void)n;(void)f;(void)a;return 0;}
"""

MAIN = """
#include <seds/corelib.h>
uint32_t board_crc32_hw(uint32_t crc, const uint8_t *data, size_t len);
void board_crc32_init(void);
volatile uint64_t sink;
void use_module(void);
void use_module(void) { %s }
int main(void) { use_module(); for (;;) {} }
void _exit(int c); void _exit(int c) { (void)c; for (;;) {} }
"""


def sh(cmd: list[str]) -> str:
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def map_sizes(map_path: Path) -> dict[str, list[int]]:
    """text/data/bss per input object from a GNU ld map (kept sections only;
    .rodata counts as text, i.e. flash)."""
    sizes: dict[str, list[int]] = {}
    lines = map_path.read_text().splitlines()
    try:
        start = next(i for i, l in enumerate(lines) if l.startswith("Linker script and memory map"))
    except StopIteration:
        return sizes
    pending = None
    entry = re.compile(r"^\s(\S+)?\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)\s+(\S+\.o)\s*$")
    for line in lines[start:]:
        m = entry.match(line)
        if m is None:
            stripped = line.strip()
            pending = stripped if line.startswith(" .") and " " not in stripped else (
                "COMMON" if stripped == "COMMON" else None)
            continue
        sect = m.group(1) or pending or ""
        pending = None
        size = int(m.group(2), 16)
        if size == 0:
            continue
        kind = 2 if (sect.startswith(".bss") or sect == "COMMON") else 1 if sect.startswith(".data") else 0
        if not (sect.startswith((".text", ".rodata", ".data", ".bss")) or sect == "COMMON"):
            continue
        sizes.setdefault(Path(m.group(3)).name, [0, 0, 0])[kind] += size
    return sizes


def fmt(t) -> str:
    return "" if t is None else f"{t[0]:>5}/{t[1]:>2}/{t[2]:>4}"


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--cc", default="arm-none-eabi-gcc")
    ap.add_argument("--json")
    ap.add_argument("--define", "-D", action="append", default=[],
                    help="extra definition for every row, e.g. SEDS_CORE_FAIL_REPORT=1")
    ap.add_argument("--board-crc32", help="a board's board_crc32.c to measure as the CRC32 baseline")
    args = ap.parse_args(argv)
    cc = shutil.which(args.cc)
    if cc is None:
        print(f"{args.cc} not found", file=sys.stderr)
        return 1
    version = sh([cc, "--version"]).splitlines()[0]
    # Cross builds default to no failure reports (CMake SEDS_CORE_FAIL_REPORT is
    # OFF when cross-compiling); -D SEDS_CORE_FAIL_REPORT=1 measures them.
    defines = list(args.define)
    if not any(d.startswith("SEDS_CORE_FAIL_REPORT") for d in defines):
        defines.append("SEDS_CORE_FAIL_REPORT=0")
    flags = FLAGS + [f"-D{d}" for d in ALL_MODULES + defines]
    link = ["-specs=nosys.specs", "-specs=nano.specs", "-nostartfiles", "-Wl,--gc-sections", "-Wl,-e,main"]
    lib_objs = {Path(s).with_suffix(".o").name for s in SOURCES}
    results: dict[str, dict] = {}
    with tempfile.TemporaryDirectory() as tmp_s:
        tmp = Path(tmp_s)
        (tmp / "stubs.c").write_text(SEDSNET_STUBS)
        (tmp / "board_crc.c").write_text(BOARD_CRC)
        (tmp / "board_crc32_inline.h").write_text(BOARD_CRC_HEADER)
        (tmp / "board_port.h").write_text(BOARD_PORT_H)
        (tmp / "board_port.c").write_text(BOARD_PORT_C)

        def build(name: str, row_flags: list[str], srcs: dict[str, Path], use_c: str) -> dict[str, list[int]]:
            d = tmp / name
            d.mkdir()
            (d / "main.c").write_text(use_c)
            objs = []
            for obj, src in {"main.o": d / "main.c", "stubs.o": tmp / "stubs.c", **srcs}.items():
                out = d / obj
                extra = ["-Wno-builtin-declaration-mismatch"] if obj == "stubs.o" else []
                subprocess.run([cc, *row_flags, *extra, "-c", str(src), "-o", str(out)], check=True)
                objs.append(str(out))
            subprocess.run([cc, *row_flags, *link, f"-Wl,-Map={d / 'out.map'}", *objs, "-o", str(d / "out.elf")],
                           check=True)
            return map_sizes(d / "out.map")

        for name, uses, defs, _over_core, note in ROWS:
            keys = {x.split("=")[0] for x in defs}
            row_flags = [f for f in flags if not (f.startswith("-D") and f[2:].split("=")[0] in keys)]
            row_flags += [f"-I{tmp}", *[f"-D{x}" for x in defs]]
            srcs = {Path(s).with_suffix(".o").name: ROOT / "src" / s for s in SOURCES}
            srcs["board_crc.o"] = tmp / "board_crc.c"
            srcs["board_port.o"] = tmp / "board_port.c"
            sizes = build(name, row_flags, srcs, MAIN % "".join("{" + USE[u] + "}" for u in uses))
            lib = [sum(v[i] for k, v in sizes.items() if k in lib_objs) for i in range(3)]
            board = sizes.get("board_crc.o")
            results[name] = {"library": dict(zip(("text", "data", "bss"), lib)),
                             "board": dict(zip(("text", "data", "bss"), board)) if board else None,
                             "note": note}
        if args.board_crc32:
            src = Path(args.board_crc32).resolve()
            inc = tmp / "boardinc"
            inc.mkdir()
            (inc / "main.h").write_text(BOARD_MAIN_H)
            use_c = (MAIN.replace("#include <seds/corelib.h>", "#include \"sedsnet.h\"\n"
                                  "bool board_crc32_install(void);\n"
                                  "uint32_t board_crc32(uint32_t, const uint8_t *, size_t);")
                     % "sink = board_crc32_install() + board_crc32(0, 0, 0);")
            sizes = build("board_file", [*FLAGS, f"-I{inc}", f"-I{src.parent.parent / 'Inc'}"],
                          {"board_file.o": src}, use_c)
            b = sizes.get("board_file.o", [0, 0, 0])
            results["board_crc32.c"] = {"library": None, "board": dict(zip(("text", "data", "bss"), b)),
                                        "note": f"the board's own {src.name}, for comparison"}
    core = results["core"]["library"]
    print(f"seds-corelib linked sizes, {version}")
    print("flags: " + " ".join(f for f in flags if not f.startswith("-I")))
    print(f"{'row':<14} {'corelib t/d/b':>14} {'+ over core':>13} {'board t/d/b':>13}  note")
    for name, r in results.items():
        lib = tuple(r["library"].values()) if r["library"] else None
        over = None
        if lib and name not in ("core", "core-report") and any(u == "core" for u in
                                                                 next((x[1] for x in ROWS if x[0] == name), [])):
            over = tuple(lib[i] - tuple(core.values())[i] for i in range(3))
        board = tuple(r["board"].values()) if r["board"] else None
        print(f"{name:<14} {fmt(lib):>14} {fmt(over):>13} {fmt(board):>13}  {r['note']}")
    print("corelib = bytes of corelib's own sections kept in the linked image (.rodata counted as flash);\n"
          "+ over core = the same minus the core row; board = the board's CRC routine kept with it")
    if args.json:
        Path(args.json).write_text(json.dumps({"compiler": version, "defines": defines, "rows": results},
                                              indent=2) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
