#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
"""SEDS CoreLib build and test entry point.

  ./build.py test                 unit tests (ASan/UBSan) with every host compiler
                                  found (gcc, clang), plus the integration test
                                  against the real SEDSnet host library when cargo
                                  is installed
  ./build.py test --no-integration
  ./build.py test --sedsnet-dir ../SEDSnet     use a local SEDSnet checkout
  ./build.py size                 linked .text/.data/.bss per module and combination, thumbv7em (-Os)
  ./build.py build                configure and build the library (host)
  ./build.py clean                remove build/

The gate for a release is a local `./build.py test` on Linux and on macOS.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "tools"))


def run(cmd: list[str], dry_run: bool = False, env: dict | None = None) -> None:
    print("+ " + " ".join(cmd), flush=True)
    if not dry_run:
        subprocess.check_call(cmd, cwd=ROOT, env=env)


def cache_matches(build_dir: Path) -> bool:
    cache = build_dir / "CMakeCache.txt"
    if not cache.is_file():
        return False
    for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("CMAKE_HOME_DIRECTORY:INTERNAL="):
            return Path(line.split("=", 1)[1]).resolve() == ROOT
    return False


def host_compilers(requested: str | None) -> list[str]:
    if requested:
        names = [c.strip() for c in requested.split(",") if c.strip()]
    else:
        names = ["gcc", "clang"]
    found = [c for c in names if shutil.which(c)]
    if requested and len(found) != len(names):
        missing = sorted(set(names) - set(found))
        raise SystemExit(f"compiler(s) not found: {', '.join(missing)}")
    if not found:
        found = ["cc"]
    return found


def configure(build_dir: Path, cc: str, extra: list[str], args: argparse.Namespace) -> None:
    if build_dir.exists() and not cache_matches(build_dir):
        print(f"Removing stale build directory: {build_dir}")
        if not args.dry_run:
            shutil.rmtree(build_dir)
    cmd = ["cmake", "-S", str(ROOT), "-B", str(build_dir), f"-DCMAKE_C_COMPILER={cc}",
           "-DCMAKE_BUILD_TYPE=Debug"]
    if shutil.which("ninja"):
        cmd += ["-G", "Ninja"]
    cmd += extra + list(args.cmake_arg)
    run(cmd, args.dry_run)


def build(build_dir: Path, args: argparse.Namespace) -> None:
    cmd = ["cmake", "--build", str(build_dir)]
    if args.parallel:
        cmd += ["--parallel", str(args.parallel)]
    run(cmd, args.dry_run)


def sanitizer_env(base: dict, platform: str) -> dict:
    """The test environment: base plus default sanitizer options, never
    overriding options the user set. LeakSanitizer only where it exists:
    Apple clang's ASan stops every test with "detect_leaks is not supported
    on this platform" when it is asked for."""
    env = dict(base)
    leaks = "0" if platform == "darwin" else "1"
    env.setdefault("ASAN_OPTIONS", f"detect_leaks={leaks}:abort_on_error=0")
    env.setdefault("UBSAN_OPTIONS", "print_stacktrace=1:halt_on_error=1")
    return env


def ctest(build_dir: Path, args: argparse.Namespace) -> None:
    cmd = ["ctest", "--test-dir", str(build_dir), "--output-on-failure"]
    if args.regex:
        cmd += ["-R", args.regex]
    run(cmd, args.dry_run, env=sanitizer_env(dict(os.environ), sys.platform))


def command_test(args: argparse.Namespace) -> None:
    integration = not args.no_integration and shutil.which("cargo") is not None
    if not args.no_integration and not integration:
        print("cargo not found: skipping the SEDSnet integration test")
    for cc in host_compilers(args.cc):
        name = Path(cc).name
        build_dir = ROOT / "build" / f"test-{name}"
        extra = ["-DSEDS_CORELIB_BUILD_TESTS=ON", "-DSEDS_CORELIB_SANITIZE=ON"]
        if integration:
            extra.append("-DSEDS_CORELIB_TEST_SEDSNET=ON")
            if args.sedsnet_dir:
                extra.append(f"-DSEDS_CORELIB_SEDSNET_SOURCE_DIR={Path(args.sedsnet_dir).resolve()}")
            if args.sedsnet_tag:
                extra.append(f"-DSEDS_CORELIB_SEDSNET_GIT_TAG={args.sedsnet_tag}")
        else:
            extra.append("-DSEDS_CORELIB_TEST_SEDSNET=OFF")
        configure(build_dir, cc, extra, args)
        build(build_dir, args)
        ctest(build_dir, args)


def command_build(args: argparse.Namespace) -> None:
    cc = host_compilers(args.cc)[0]
    build_dir = ROOT / "build" / f"host-{Path(cc).name}"
    configure(build_dir, cc, [], args)
    build(build_dir, args)


def command_size(args: argparse.Namespace) -> None:
    import size_report

    extra = ["--json", args.json] if args.json else []
    for d in args.define:
        extra += ["--define", d]
    if args.board_crc32:
        extra += ["--board-crc32", args.board_crc32]
    size_report.main(["--cc", args.arm_cc] + extra)


def command_clean(args: argparse.Namespace) -> None:
    target = ROOT / "build"
    print(f"remove {target}")
    if target.exists() and not args.dry_run:
        shutil.rmtree(target)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--dry-run", action="store_true")
    sub = parser.add_subparsers(dest="command", required=True)

    def common(p: argparse.ArgumentParser) -> None:
        p.add_argument("--cc", help="host compiler(s), comma separated (default: gcc,clang where found)")
        p.add_argument("--parallel", "-j", type=int)
        p.add_argument("--cmake-arg", action="append", default=[], help="extra CMake argument")

    t = sub.add_parser("test", help="host unit tests (+ integration test)")
    common(t)
    t.add_argument("--no-integration", action="store_true", help="skip the real-SEDSnet test")
    t.add_argument("--sedsnet-dir", help="local SEDSnet checkout for the integration test")
    t.add_argument("--sedsnet-tag", help="SEDSnet tag or commit to fetch (default in CMakeLists.txt)")
    t.add_argument("--regex", "-R", help="only tests matching this")
    t.set_defaults(func=command_test)

    b = sub.add_parser("build", help="configure and build the library")
    common(b)
    b.set_defaults(func=command_build)

    s = sub.add_parser("size", help="per-module sizes for thumbv7em")
    s.add_argument("--arm-cc", default="arm-none-eabi-gcc")
    s.add_argument("--json", help="also write the figures as JSON here")
    s.add_argument("--define", "-D", action="append", default=[], help="extra definition, e.g. SEDS_CORE_FAIL_REPORT=1")
    s.add_argument("--board-crc32", help="a board's board_crc32.c to measure as the CRC32 baseline")
    s.set_defaults(func=command_size)

    c = sub.add_parser("clean", help="remove build/")
    c.set_defaults(func=command_clean)

    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
