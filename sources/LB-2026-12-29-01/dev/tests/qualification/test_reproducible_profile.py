"""Profile-selection and resolved-output observation fixtures (no native build)."""
import json
import os
import shutil
import subprocess
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import audit_qualification as audit
from audit_qualification import Rejected
from build_qualification import qualification_command, verify_reproducible_profile


class ProfileFixtures(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="luma-repro-profile-")
        self.addCleanup(self.temp.cleanup)
        base = Path(self.temp.name).resolve()
        self.source, self.sdk, self.build = base / "source", base / "sdk", base / "esp32"
        self.project = self.source / "firmware"
        self.project.mkdir(parents=True)
        self.sdk.mkdir()
        self.build.mkdir()
        (self.build / "config").mkdir()
        (self.build / "bootloader/config").mkdir(parents=True)
        self.config = (self.build / "sdkconfig")
        self.config.write_text("CONFIG_APP_REPRODUCIBLE_BUILD=y\nCONFIG_COMPILER_HIDE_PATHS_MACROS=y\n"
                               "# CONFIG_APP_COMPILE_TIME_DATE is not set\n"
                               "# CONFIG_BOOTLOADER_COMPILE_TIME_DATE is not set\n", encoding="ascii")
        self.app_header = self.build / "config/sdkconfig.h"
        self.boot_header = self.build / "bootloader/config/sdkconfig.h"
        self.header = "#define CONFIG_APP_REPRODUCIBLE_BUILD 1\n#define CONFIG_COMPILER_HIDE_PATHS_MACROS 1\n"
        for path in (self.app_header, self.boot_header):
            path.write_text(self.header, encoding="ascii")
        self.rules = [f"-fdebug-prefix-map={path}={label}" for path, label in
                      ((self.sdk, "/IDF"), (self.project, "/IDF_PROJECT"), (self.build, "/IDF_BUILD"))]
        self.rows = [{"directory": str(self.build), "file": str(self.project / "main" / name),
                      "arguments": ["xtensa-esp32-elf-g++", *self.rules, "-specs=" + str(self.build / "specs/picolibc.specs"), "-Os", "-c", name]}
                     for name in ("qualification_core.cpp", "qualification_main.cpp")]
        self.write_db()

    def write_db(self):
        (self.build / "compile_commands.json").write_text(json.dumps(self.rows), encoding="ascii")

    def observe(self):
        return verify_reproducible_profile(self.build, self.sdk, self.source)

    def test_explicit_opt_in_only(self):
        canonical = qualification_command(self.sdk, self.build, "esp32", "picolibc", source_root=self.source)
        expected = [sys.executable, str(self.sdk / "tools/idf.py"), "-G", "Ninja", "-C", str(self.project),
                    "-B", str(self.build), "-DLUMA_BUILD_MODE=qualification", "-DIDF_TARGET=esp32",
                    "-DSDKCONFIG=" + str(self.config), "build"]
        self.assertEqual(canonical, expected)
        self.assertEqual(qualification_command(self.sdk, self.build, "esp32", "picolibc", True, source_root=self.source),
                         expected[:-1] + ["-DLUMA_QUALIFICATION_REPRODUCIBLE=on", "build"])
        self.assertEqual(qualification_command(self.sdk, self.build, "esp32", "newlib", source_root=self.source),
                         expected[:-1] + ["-DLUMA_QUALIFICATION_LIBC=newlib", "build"])
        with self.assertRaises(Rejected):
            qualification_command(self.sdk, self.build, "esp32", "newlib", True, source_root=self.source)
        with self.assertRaises(Rejected):
            qualification_command(self.sdk, self.build, "esp32", "picolibc", "on", source_root=self.source)

    def test_config_overlay_does_not_change_default_files(self):
        overlay = ROOT / "firmware/sdkconfig.defaults.reproducible"
        self.assertEqual([l for l in overlay.read_text().splitlines() if l and not l.startswith("#")],
                         ["CONFIG_APP_REPRODUCIBLE_BUILD=y"])
        cmake = (ROOT / "firmware/CMakeLists.txt").read_text()
        self.assertIn('set(LUMA_QUALIFICATION_REPRODUCIBLE "off")', cmake)
        self.assertIn('if(LUMA_QUALIFICATION_REPRODUCIBLE STREQUAL "on")', cmake)
        self.assertIn('list(APPEND SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_SOURCE_DIR}/sdkconfig.defaults.reproducible")', cmake)

    def test_resolved_profile_and_env(self):
        with patch.dict(os.environ, {"SOURCE_DATE_EPOCH": "17"}):
            report = self.observe()
        self.assertEqual(report["source_date_epoch"], "17")
        self.assertEqual(report["source_date_epoch_policy"], "inherited, not manipulated")
        self.assertEqual(len(report["selected_first_party_compile_rows"]), 2)
        self.assertEqual(len(report["generated_config_headers"]), 2)
        self.assertEqual(report["byte_reproducibility"], "NOT ATTESTED BY PROFILE CHECK")

    def test_wrong_resolved_configuration(self):
        self.config.write_text(self.config.read_text().replace("CONFIG_APP_REPRODUCIBLE_BUILD=y", "CONFIG_APP_REPRODUCIBLE_BUILD=n"))
        with self.assertRaises(Rejected):
            self.observe()

    def test_timestamp_enabled(self):
        self.config.write_text(self.config.read_text().replace("# CONFIG_BOOTLOADER_COMPILE_TIME_DATE is not set", "CONFIG_BOOTLOADER_COMPILE_TIME_DATE=y"))
        with self.assertRaises(Rejected):
            self.observe()

    def test_even_zero_timestamp_macro_rejected(self):
        self.app_header.write_text(self.header + "#define CONFIG_APP_COMPILE_TIME_DATE 0\n")
        with self.assertRaises(Rejected):
            self.observe()

    def test_bootloader_header_missing(self):
        self.boot_header.unlink()
        with self.assertRaises((Rejected, OSError)):
            self.observe()

    def test_conflicting_debug_prefix(self):
        self.rows[0]["arguments"].append(f"-fdebug-prefix-map={self.build}=/OTHER")
        self.write_db()
        with self.assertRaises(Rejected):
            self.observe()

    def test_missing_debug_prefix(self):
        self.rows[1]["arguments"].remove(self.rules[2])
        self.write_db()
        with self.assertRaises(Rejected):
            self.observe()

    def test_conflicting_or_missing_specs(self):
        expected = "-specs=" + str(self.build / "specs/picolibc.specs")
        self.rows[0]["arguments"].remove(expected)
        self.write_db()
        with self.assertRaises(Rejected):
            self.observe()
        self.rows[0]["arguments"].extend([expected, "-specs=/other/specs"])
        self.write_db()
        with self.assertRaises(Rejected):
            self.observe()

    def test_missing_or_duplicate_tu(self):
        second = self.rows.pop()
        self.write_db()
        with self.assertRaises(Rejected):
            self.observe()
        self.rows.extend([second, self.rows[0]])
        self.write_db()
        with self.assertRaises(Rejected):
            self.observe()


class OptimizationGuardFixtures(unittest.TestCase):
    """Guard the explicit non-product -O2 opt-in, without relaxing -Os."""

    def test_effective_optimization_marker(self):
        marker = audit.PERFORMANCE_MARKER
        cases = (
            ("size", [], True),
            ("performance", [marker], True),
            ("size", [marker], False),
            ("performance", [], False),
            ("performance", [marker, marker], False),
            ("performance", [marker.replace("=1", "=0")], False),
            ("performance", [marker, "-ULUMA_QUALIFICATION_PERFORMANCE"], False),
            ("performance", ["-D", "LUMA_QUALIFICATION_PERFORMANCE=1"], False),
            ("performance", ["-Wp,-D,LUMA_QUALIFICATION_PERFORMANCE=1"], False),
            ("performance", [marker, "-DLUMA_QUALIFICATION_PERFORMANCE_extra=1"], False),
            ("size", ["-ULUMA_QUALIFICATION_PERFORMANCE"], False),
            ("size", ["-Wp,-D,LUMA_QUALIFICATION_PERFORMANCE=1"], False),
        )
        with tempfile.TemporaryDirectory(prefix="luma-optimization-marker-") as path:
            root = Path(path).resolve()
            main = root / "firmware/main"
            main.mkdir(parents=True)
            compiler = root / "xtensa-esp32-elf-g++"
            compiler.write_bytes(b"inert compiler fixture")
            names = ("qualification_main.cpp", "qualification_core.cpp")
            for name in names:
                (main / name).write_bytes(b"// inert")
            for profile, markers, valid in cases:
                with self.subTest(profile=profile, markers=markers):
                    raw = json.dumps([
                        {"directory": str(root), "file": str(main / name),
                         "arguments": [str(compiler), "-std=c++20",
                                       audit.OPTIMIZATION_FLAGS[profile],
                                       "-fno-exceptions", "-fno-rtti", "-DLUMA_QUALIFICATION_ONLY=1",
                                       *markers, "-c", str(main / name)]}
                        for name in names])
                    if valid:
                        self.assertEqual(audit.verify_compiles(raw, "esp32", root,
                                                               optimization=profile)["translation_units"], 2)
                    else:
                        with self.assertRaisesRegex(Rejected, "optimization compile profile marker"):
                            audit.verify_compiles(raw, "esp32", root, optimization=profile)

    def test_resolved_performance_reproducible_config(self):
        resolved = {
            "CONFIG_IDF_TARGET": '"esp32"', "CONFIG_IDF_TARGET_ESP32": "y",
            "CONFIG_ESPTOOLPY_FLASHSIZE_4MB": "y", "CONFIG_PARTITION_TABLE_CUSTOM": "y",
            "CONFIG_PARTITION_TABLE_MD5": "y",
            "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME": '"../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"',
            "CONFIG_PARTITION_TABLE_OFFSET": "0xe000", "CONFIG_ESP_MAIN_TASK_STACK_SIZE": "8192",
            "CONFIG_ESP32_REV_MIN_FULL": "300", "CONFIG_ESP_REV_MIN_FULL": "300",
            "CONFIG_ESP_REV_MAX_FULL": "399", "CONFIG_COMPILER_OPTIMIZATION_SIZE": "n",
            "CONFIG_COMPILER_OPTIMIZATION_PERF": "y", "CONFIG_LIBC_PICOLIBC": "y",
            "CONFIG_APP_REPRODUCIBLE_BUILD": "y", "CONFIG_COMPILER_HIDE_PATHS_MACROS": "y",
            "CONFIG_APP_COMPILE_TIME_DATE": "n", "CONFIG_BOOTLOADER_COMPILE_TIME_DATE": "n",
        }
        def raw(values):
            return "".join(f"{k}={v}\n" for k, v in values.items()).encode("ascii")
        self.assertEqual(audit.verify_config(raw(resolved), "esp32", optimization="performance"), (300, 399))
        for key, value in (("CONFIG_APP_REPRODUCIBLE_BUILD", "n"),
                           ("CONFIG_COMPILER_HIDE_PATHS_MACROS", "n"),
                           ("CONFIG_APP_COMPILE_TIME_DATE", "y"),
                           ("CONFIG_BOOTLOADER_COMPILE_TIME_DATE", "y")):
            with self.subTest(key=key), self.assertRaisesRegex(Rejected, "performance experiment requires resolved reproducible config"):
                audit.verify_config(raw({**resolved, key: value}), "esp32", optimization="performance")
        default = {**resolved, "CONFIG_COMPILER_OPTIMIZATION_SIZE": "y",
                   "CONFIG_COMPILER_OPTIMIZATION_PERF": "n", "CONFIG_APP_REPRODUCIBLE_BUILD": "n",
                   "CONFIG_COMPILER_HIDE_PATHS_MACROS": "n"}
        self.assertEqual(audit.verify_config(raw(default), "esp32"), (300, 399))

    def test_component_marker_is_conditional(self):
        cmake = (ROOT / "firmware/main/CMakeLists.txt").read_text()
        block = ('if(LUMA_QUALIFICATION_OPTIMIZATION STREQUAL "performance")\n'
                 '    target_compile_definitions(${COMPONENT_LIB} PRIVATE LUMA_QUALIFICATION_PERFORMANCE=1)\n'
                 'endif()')
        self.assertEqual(cmake.count("LUMA_QUALIFICATION_PERFORMANCE"), 1)
        self.assertIn(block, cmake)
        self.assertIn('set(LUMA_QUALIFICATION_OPTIMIZATION "size")',
                      (ROOT / "firmware/CMakeLists.txt").read_text())

    @unittest.skipUnless(shutil.which("g++"), "host GNU preprocessor unavailable")
    def test_source_guard_preprocessor_boundaries(self):
        # Actual source preprocessor directives only; no SDK, link, or execution.
        entry = (ROOT / "firmware/main/qualification_main.cpp").read_text()
        start = entry.index("#if !defined(CONFIG_ESPTOOLPY_FLASHSIZE_4MB)")
        end = entry.index("#if !defined(CONFIG_PARTITION_TABLE_CUSTOM)", start)
        guard = entry[start:end]
        size = {"CONFIG_ESPTOOLPY_FLASHSIZE_4MB": 1,
                "CONFIG_COMPILER_OPTIMIZATION_SIZE": 1, "CONFIG_LIBC_PICOLIBC": 1}
        newlib = {"CONFIG_ESPTOOLPY_FLASHSIZE_4MB": 1,
                  "CONFIG_COMPILER_OPTIMIZATION_SIZE": 1, "CONFIG_LIBC_NEWLIB": 1,
                  "LUMA_QUALIFICATION_NEWLIB": 1}
        perf = {"CONFIG_ESPTOOLPY_FLASHSIZE_4MB": 1,
                "CONFIG_COMPILER_OPTIMIZATION_PERF": 1, "CONFIG_LIBC_PICOLIBC": 1,
                "LUMA_QUALIFICATION_PERFORMANCE": 1, "CONFIG_APP_REPRODUCIBLE_BUILD": 1,
                "CONFIG_COMPILER_HIDE_PATHS_MACROS": 1}
        def absent(values, key):
            return {k: v for k, v in values.items() if k != key}
        cases = (
            (size, None), (newlib, None), (perf, None),
            (absent(perf, "LUMA_QUALIFICATION_PERFORMANCE"), "resolved -Os candidate"),
            ({**size, "LUMA_QUALIFICATION_PERFORMANCE": 1}, "resolved -O2 configuration"),
            ({**perf, "LUMA_QUALIFICATION_PERFORMANCE": 0}, "resolved -O2 configuration"),
            ({**perf, "CONFIG_COMPILER_OPTIMIZATION_SIZE": 1}, "resolved -O2 configuration"),
            (absent(perf, "CONFIG_COMPILER_OPTIMIZATION_PERF"), "resolved -O2 configuration"),
            (absent(perf, "CONFIG_APP_REPRODUCIBLE_BUILD"), "resolved reproducible configuration"),
            (absent(perf, "CONFIG_COMPILER_HIDE_PATHS_MACROS"), "resolved reproducible configuration"),
            ({**perf, "CONFIG_APP_COMPILE_TIME_DATE": 0}, "resolved reproducible configuration"),
            ({**perf, "CONFIG_BOOTLOADER_COMPILE_TIME_DATE": 1}, "resolved reproducible configuration"),
            ({**perf, "LUMA_QUALIFICATION_NEWLIB": 1}, "resolved Picolibc configuration"),
            ({**perf, "CONFIG_LIBC_NEWLIB": 1}, "resolved Picolibc configuration"),
            ({**size, "CONFIG_COMPILER_OPTIMIZATION_DEBUG": 1}, "unexpected qualification optimization"),
            ({**size, "CONFIG_ESPTOOLPY_FLASHSIZE_4MB": 0}, "resolved 4MiB candidate"),
        )
        compiler = shutil.which("g++")
        for macros, error in cases:
            with self.subTest(macros=macros, error=error):
                data = "".join(f"#define {k} {v}\n" for k, v in macros.items()) + guard
                proc = subprocess.run([compiler, "-E", "-x", "c++", "-std=c++20", "-"],
                                      input=data, text=True, capture_output=True, timeout=30)
                if error:
                    self.assertNotEqual(proc.returncode, 0)
                    self.assertIn(error, proc.stderr)
                else:
                    self.assertEqual(proc.returncode, 0, proc.stderr)


if __name__ == "__main__":
    unittest.main()
