#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
"""Per-module flash and RAM of seds-corelib for thumbv7em (Cortex-M4F), built
like the boards: arm-none-eabi-gcc -Os -mthumb -mcpu=cortex-m4 -mfpu=fpv4-sp-d16
-mfloat-abi=hard -ffunction-sections -fdata-sections.

Two figures per module:
  object  .text/.data/.bss of the module's object file (every function);
  linked  bytes the module adds to a small image that calls every one of its
          public functions, linked with --gc-sections (what a board that uses
          all of the module pays; LTO only lowers it further).
Header-only modules (STAMP, HEALTH) are measured as the static inline
functions instantiated in a test unit.
"""
from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FLAGS = ["-std=c11", "-Os", "-mthumb", "-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard",
         "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra", "-Werror",
         f"-I{ROOT / 'include'}", f"-I{ROOT / 'tests' / 'stub'}"]

MODULES = {
    "core+safety": {"src": ["core.c", "safety.c"], "defs": [], "use": """
        seds_core_port_t p = {0}; seds_core_config_t c = SEDS_CORE_CONFIG_DEFAULT;
        (void)seds_core_init(&p, &c); (void)seds_core_declare_safety_types(0);
        (void)seds_core_tuning_no_batch(true); (void)seds_core_last_failure();
        seds_core_set_router(0); (void)seds_core_router_enter(); (void)seds_core_router_leave();"""},
    "stamp": {"src": [], "defs": ["SEDS_CORE_WITH_STAMP=1"], "use": """
        volatile uint64_t k = seds_core_stamp_key((uint16_t)sink, sink);
        sink = seds_core_stamp_ms(k) + seds_core_stamp_epoch(k);"""},
    "crc32": {"src": ["crc32.c"], "defs": ["SEDS_CORE_WITH_CRC32=1"], "use": """
        (void)seds_core_crc32_install(0); sink = seds_core_crc32(0, 0, 0) + seds_core_crc32_state();"""},
    "log": {"src": ["log.c"], "defs": ["SEDS_CORE_WITH_LOG=1"], "use": """
        (void)seds_core_log_error(true, "x %d", 1); (void)seds_core_print_error(-1);"""},
    "persist": {"src": ["persist.c", "crc32.c"], "defs": ["SEDS_CORE_WITH_PERSIST=1", "SEDS_CORE_WITH_CRC32=1"],
                "note": "includes the software CRC it uses", "use": """
        static const seds_core_record_t r = {1, 2, 1, 4}; uint32_t v = 0;
        (void)seds_core_record_store(&r, &v); (void)seds_core_record_load(&r, &v, 0);"""},
    "health": {"src": [], "defs": ["SEDS_CORE_WITH_HEALTH=1"], "use": """
        uint32_t w[24]; int16_t t = 0; seds_core_health_begin(w, sink, 1000);
        seds_core_health_put_tlsf(w, 1, 2, 3, 4);
        (void)seds_core_temperature_convert((uint32_t)sink, 1, 2, 3, 4, 30, 130, &t);
        w[1] |= seds_core_temperature_pack(t, (uint32_t)sink); sink = w[1] + w[3];"""},
    "router": {"src": ["router.c"], "defs": ["SEDS_CORE_WITH_ROUTER=1"], "use": """
        seds_core_utc_t u; (void)seds_core_unix_ms_to_utc(sink, &u);
        (void)seds_core_log_typed(1, &u, 1, 4, false); (void)seds_core_log_string(1, "a", false);
        (void)seds_core_dispatch_tx(); (void)seds_core_process_rx();
        (void)seds_core_dispatch_tx_timeout(1); (void)seds_core_process_rx_timeout(1);
        (void)seds_core_configure_timesync_locked(0); sink = seds_core_unix_ms();
        seds_core_set_unix_time_ms(sink);"""},
    "router-cons": {"src": ["router.c"], "defs": ["SEDS_CORE_WITH_ROUTER=1"],
                    "note": "ROUTER as a time consumer uses it (no local time set)", "use": """
        uint32_t u = 0;
        (void)seds_core_log_typed(1, &u, 1, 4, false); (void)seds_core_log_string(1, "a", false);
        (void)seds_core_dispatch_tx(); (void)seds_core_process_rx();
        (void)seds_core_dispatch_tx_timeout(1); (void)seds_core_process_rx_timeout(1);
        (void)seds_core_configure_timesync_locked(0); sink = seds_core_unix_ms();"""},
}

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
volatile uint64_t sink;
void use_module(void);
void use_module(void) { %s }
int main(void) { use_module(); for (;;) {} }
void _exit(int c); void _exit(int c) { (void)c; for (;;) {} }
"""


def sh(cmd: list[str]) -> str:
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def size_of(size_tool: str, path: Path) -> tuple[int, int, int]:
    out = sh([size_tool, "-B", str(path)]).splitlines()[1].split()
    return int(out[0]), int(out[1]), int(out[2])


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--cc", default="arm-none-eabi-gcc")
    ap.add_argument("--json")
    ap.add_argument("--define", "-D", action="append", default=[], help="extra definition, e.g. SEDS_CORE_FAIL_TEXT=0")
    args = ap.parse_args(argv)
    cc = shutil.which(args.cc)
    if cc is None:
        print(f"{args.cc} not found", file=sys.stderr)
        return 1
    size_tool = str(Path(cc).with_name(Path(cc).name.replace("gcc", "size")))
    version = sh([cc, "--version"]).splitlines()[0]
    results = {}
    with tempfile.TemporaryDirectory() as tmp_s:
        tmp = Path(tmp_s)
        (tmp / "stubs.c").write_text(SEDSNET_STUBS)
        link = ["-specs=nosys.specs", "-specs=nano.specs", "-nostartfiles", "-Wl,--gc-sections",
                "-Wl,-e,main", "-Wno-builtin-declaration-mismatch"]

        FLAGS.extend(f"-D{d}" for d in args.define)

        def image(name: str, defs: list[str], srcs: list[str], use: str) -> Path:
            main_c = tmp / f"{name}_main.c"
            main_c.write_text(MAIN % use)
            out = tmp / f"{name}.elf"
            cmd = [cc, *FLAGS, *[f"-D{d}" for d in defs], *link, str(main_c), str(tmp / "stubs.c"),
                   *[str(ROOT / "src" / s) for s in srcs], "-o", str(out)]
            subprocess.run(cmd, check=True)
            return out

        base = size_of(size_tool, image("base", [], [], "sink = 1;"))
        core_image = size_of(size_tool, image("core_only", [], ["core.c", "safety.c"], MODULES["core+safety"]["use"]))
        for name, mod in MODULES.items():
            objs = (0, 0, 0)
            for s in mod["src"]:
                obj = tmp / f"{name}_{s}.o"
                subprocess.run([cc, *FLAGS, *[f"-D{d}" for d in mod["defs"]], "-c",
                                str(ROOT / "src" / s), "-o", str(obj)], check=True)
                t, d, b = size_of(size_tool, obj)
                objs = (objs[0] + t, objs[1] + d, objs[2] + b)
            core_use = MODULES["core+safety"]["use"]
            if name == "core+safety":
                linked = size_of(size_tool, image(name, mod["defs"], mod["src"], mod["use"]))
                core = base
            else:
                srcs = ["core.c", "safety.c", *[s for s in mod["src"] if s not in ("core.c", "safety.c")]]
                linked = size_of(size_tool, image(name, mod["defs"], srcs, core_use + mod["use"]))
                core = core_image
            delta = tuple(linked[i] - core[i] for i in range(3))
            results[name] = {"object": dict(zip(("text", "data", "bss"), objs)),
                             "linked": dict(zip(("text", "data", "bss"), delta)),
                             "note": mod.get("note", "")}
    print(f"seds-corelib sizes, {version}")
    print("flags: " + " ".join(f for f in FLAGS if not f.startswith("-I")))
    print(f"{'module':<12} {'object text/data/bss':>22} {'linked text/data/bss':>22}  note")
    for name, r in results.items():
        o, l = r["object"], r["linked"]
        print(f"{name:<12} {o['text']:>10}/{o['data']:>4}/{o['bss']:>5} {l['text']:>10}/{l['data']:>4}/{l['bss']:>5}"
              f"  {r['note']}")
    print("linked = bytes added to an image that calls every public function of the module "
          "(core+safety: over an empty image; others: over core+safety)")
    if args.json:
        Path(args.json).write_text(json.dumps({"compiler": version, "modules": results}, indent=2) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
