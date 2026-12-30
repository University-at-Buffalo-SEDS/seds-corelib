# The sanitizer environment build.py gives the tests, per platform (simulated).
# SPDX-License-Identifier: GPL-2.0-only (see LICENSE)
import importlib.util
import unittest
from pathlib import Path

_spec = importlib.util.spec_from_file_location("seds_corelib_build", Path(__file__).resolve().parents[2] / "build.py")
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)


class SanitizerEnv(unittest.TestCase):
    def test_linux_detects_leaks(self):
        env = build.sanitizer_env({}, "linux")
        self.assertEqual(env["ASAN_OPTIONS"], "detect_leaks=1:abort_on_error=0")
        self.assertEqual(env["UBSAN_OPTIONS"], "print_stacktrace=1:halt_on_error=1")

    def test_macos_has_no_leak_sanitizer(self):
        env = build.sanitizer_env({}, "darwin")
        self.assertEqual(env["ASAN_OPTIONS"], "detect_leaks=0:abort_on_error=0")
        self.assertEqual(env["UBSAN_OPTIONS"], "print_stacktrace=1:halt_on_error=1")

    def test_user_options_kept(self):
        for platform in ("linux", "darwin"):
            env = build.sanitizer_env({"ASAN_OPTIONS": "x=1", "UBSAN_OPTIONS": "y=2", "PATH": "/bin"}, platform)
            self.assertEqual(env["ASAN_OPTIONS"], "x=1")
            self.assertEqual(env["UBSAN_OPTIONS"], "y=2")
            self.assertEqual(env["PATH"], "/bin")

    def test_base_not_changed(self):
        base = {}
        build.sanitizer_env(base, "linux")
        self.assertEqual(base, {})


if __name__ == "__main__":
    unittest.main()
