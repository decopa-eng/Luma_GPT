"""Inert optimization guard/comparison fixtures; no SDK build or target execution."""
import copy
import json
from pathlib import Path, PurePosixPath
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import audit_qualification as a
import build_qualification as b
import run_optimization_comparison as o


def config(profile):
    return {**{k: ("y" if k == a.OPTIMIZATION_CONFIG[profile] else "n") for k in a.OPTIMIZATION_CONFIG.values()},
            **{key: ("y" if profile == "size" else "n") for key in o.ALIASES},
            "CONFIG_LIBC_PICOLIBC": "y", "CONFIG_APP_REPRODUCIBLE_BUILD": "y",
            "CONFIG_COMPILER_HIDE_PATHS_MACROS": "y", "CONFIG_COMPILER_CXX_EXCEPTIONS": "n"}


def config_audit_bytes(profile):
    cfg = config(profile)
    cfg.update({"CONFIG_IDF_TARGET": '"esp32"', "CONFIG_IDF_TARGET_ESP32": "y",
                "CONFIG_ESPTOOLPY_FLASHSIZE_4MB": "y", "CONFIG_PARTITION_TABLE_CUSTOM": "y",
                "CONFIG_PARTITION_TABLE_MD5": "y",
                "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME": '"../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"',
                "CONFIG_PARTITION_TABLE_OFFSET": "0xe000", "CONFIG_ESP_MAIN_TASK_STACK_SIZE": "8192",
                "CONFIG_ESP32_REV_MIN_FULL": "300", "CONFIG_ESP_REV_MIN_FULL": "300",
                "CONFIG_ESP_REV_MAX_FULL": "399"})
    return "".join(f"{k}={v}\n" for k, v in cfg.items()).encode()


def header(profile):
    lines = ["#pragma once", "#define CONFIG_APP_REPRODUCIBLE_BUILD 1",
             "#define " + a.OPTIMIZATION_CONFIG[profile] + " 1"]
    if profile == "size":
        lines.extend("#define " + key + " " + value for key, value in o.ALIASES.items())
    return ("\n".join(lines) + "\n").encode()


def observed(profile):
    cfg = config(profile)
    build = PurePosixPath("/tmp") / profile / "esp32"
    flag = a.OPTIMIZATION_FLAGS[profile]
    marker = [o.PERFORMANCE_MARKER] if profile == "performance" else []
    views = {name: o.project_argv(["c++", "-std=c++20", *marker, "-I" + str(build) + "/config",
                                  flag, "-c", name], build, profile, need_choice=True) for name in o.FIRST_PARTY}
    return {"optimization_profile": profile, "effective_optimization": flag, "config_values": cfg,
            "resolved_optimization_values": o.profile_config(cfg, profile),
            "first_party_expanded_argv": views,
            "optimization_headers": {k: o.header_projection(header(profile), profile) for k in o.HEADER_PATHS},
            "reproducible_profile": {"resolved_config": {"CONFIG_APP_REPRODUCIBLE_BUILD": "y"},
                                    "source_date_epoch": None, "source_date_epoch_policy": "inherited, not manipulated"},
            "reproducible_inputs": {"specs/picolibc.specs": {"raw": o.dig(b"same specs")},
                                    "toolchain/ldflags": {"path_view_sha256": "same link response"}},
            "structure": {"compile": {"translation_units": 2}},
            "artifacts": {a.PROJECT + ".bin": o.dig(b"size" if profile == "size" else b"performance"),
                          "bootloader/bootloader.bin": o.dig(b"same boot image")},
            "component_archives": {"esp-idf/main/libmain.a": o.dig(b"size" if profile == "size" else b"performance")}}


class ProfileTests(unittest.TestCase):
    def test_explicit_opt_in(self):
        root, sdk, build = (Path("root"), Path("sdk"), Path("build"))
        baseline = b.qualification_command(sdk, build, "esp32", "picolibc", True, source_root=root)
        self.assertNotIn("-DLUMA_QUALIFICATION_OPTIMIZATION=performance", baseline)
        self.assertEqual(b.qualification_command(sdk, build, "esp32", "picolibc", True,
                                                 source_root=root, optimization="performance"),
                         baseline[:-1] + ["-DLUMA_QUALIFICATION_OPTIMIZATION=performance", "build"])
        for libc, repro, profile in (("newlib", True, "performance"), ("picolibc", False, "performance"),
                                    ("picolibc", True, "lto")):
            with self.subTest(libc=libc, repro=repro, profile=profile), self.assertRaises(a.Rejected):
                b.qualification_command(sdk, build, "esp32", libc, repro, source_root=root, optimization=profile)

    def test_default_unchanged_and_overlay(self):
        cmake = (ROOT / "firmware/CMakeLists.txt").read_text()
        self.assertIn('set(LUMA_QUALIFICATION_OPTIMIZATION "size")', cmake)
        self.assertIn('list(APPEND SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_SOURCE_DIR}/sdkconfig.defaults.performance")', cmake)
        self.assertIn("CONFIG_COMPILER_OPTIMIZATION_SIZE=y", (ROOT / "firmware/sdkconfig.defaults").read_text())
        self.assertEqual(a.config_values((ROOT / "firmware/sdkconfig.defaults.performance").read_bytes()),
                         {"CONFIG_COMPILER_OPTIMIZATION_SIZE": "n", "CONFIG_COMPILER_OPTIMIZATION_PERF": "y"})

    def test_resolved_structural_config(self):
        size, perf = config_audit_bytes("size"), config_audit_bytes("performance")
        self.assertEqual(a.verify_config(size, "esp32"), (300, 399))
        self.assertEqual(a.verify_config(perf, "esp32", optimization="performance"), (300, 399))
        for raw, profile in ((size, "performance"), (perf, "size"),
                             (perf.replace(b"CONFIG_COMPILER_OPTIMIZATION_SIZE=n", b"CONFIG_COMPILER_OPTIMIZATION_SIZE=y"), "performance"),
                             (perf.replace(b"CONFIG_APP_REPRODUCIBLE_BUILD=y", b"CONFIG_APP_REPRODUCIBLE_BUILD=n"), "performance")):
            with self.subTest(profile=profile, raw=raw), self.assertRaises(a.Rejected):
                a.verify_config(raw, "esp32", optimization=profile)

    def test_wrong_alias_is_rejected(self):
        value = config("performance")
        value["CONFIG_OPTIMIZATION_LEVEL_RELEASE"] = "y"
        with self.assertRaisesRegex(a.Rejected, "inconsistent optimization alias"):
            o.profile_config(value, "performance")

    def test_header_same_except_choice(self):
        x, y = (o.header_projection(header(k), k) for k in o.PROFILES)
        self.assertEqual(x["non_optimization_sha256"], y["non_optimization_sha256"])
        self.assertNotEqual(x["raw"], y["raw"])
        mutated = o.header_projection(header("performance") + b"#define CONFIG_OTHER_INPUT 1\n", "performance")
        self.assertNotEqual(x["non_optimization_sha256"], mutated["non_optimization_sha256"])

    def test_header_mutants(self):
        for extra in (b"#define CONFIG_COMPILER_OPTIMIZATION_SIZE 1\n",
                      b"#define CONFIG_COMPILER_OPTIMIZATION_PERF 1\n",
                      b"#define CONFIG_OPTIMIZATION_LEVEL_RELEASE 1\n"):
            with self.subTest(extra=extra), self.assertRaises(a.Rejected):
                o.header_projection(header("performance") + extra, "performance")

    def test_effective_optimization_audit(self):
        with tempfile.TemporaryDirectory() as path:
            work = Path(path).resolve()
            main = work / "firmware/main"
            main.mkdir(parents=True)
            compiler = work / "xtensa-esp32-elf-g++"
            compiler.write_bytes(b"inert compiler bytes")
            for name in o.FIRST_PARTY:
                (main / name).write_bytes(b"// inert fixture")
            def raw(flag, marker=None):
                if marker is None:
                    marker = [o.PERFORMANCE_MARKER] if flag == "-O2" else []
                return json.dumps([{"directory": str(work), "file": str(main / n),
                                    "arguments": [str(compiler), "-std=c++20", flag, "-fno-exceptions", "-fno-rtti",
                                                  "-DLUMA_QUALIFICATION_ONLY=1", *marker, "-c", str(main / n)]} for n in o.FIRST_PARTY])
            self.assertEqual(a.verify_compiles(raw("-Os"), "esp32", work)["translation_units"], 2)
            self.assertEqual(a.verify_compiles(raw("-O2"), "esp32", work, optimization="performance")["translation_units"], 2)
            with self.assertRaisesRegex(a.Rejected, "effective optimization"):
                a.verify_compiles(raw("-O2"), "esp32", work)
            with self.assertRaisesRegex(a.Rejected, "effective optimization"):
                a.verify_compiles(raw("-Os"), "esp32", work, optimization="performance")
            for profile, flag, marker in (
                ("performance", "-O2", []),
                ("performance", "-O2", [o.PERFORMANCE_MARKER, o.PERFORMANCE_MARKER]),
                ("performance", "-O2", ["-D" + o.PERFORMANCE_MARKER_NAME + "=0"]),
                ("performance", "-O2", ["-D", o.PERFORMANCE_MARKER_NAME + "=1"]),
                ("performance", "-O2", [o.PERFORMANCE_MARKER, "-U" + o.PERFORMANCE_MARKER_NAME]),
                ("size", "-Os", [o.PERFORMANCE_MARKER]),
            ):
                with self.subTest(profile=profile, marker=marker), self.assertRaisesRegex(a.Rejected, "marker"):
                    a.verify_compiles(raw(flag, marker), "esp32", work, optimization=profile)


class ComparisonTests(unittest.TestCase):
    def test_argument_projection_keeps_order_and_count(self):
        x, y = PurePosixPath("/a"), PurePosixPath("/b")
        p = o.project_argv(["g++", "-I/a/config", "-Os", "-Os", "-c", "file"], x, "size", need_choice=True)
        q = o.project_argv(["g++", o.PERFORMANCE_MARKER, "-I/b/config", "-O2", "-O2", "-c", "file"],
                           y, "performance", need_choice=True)
        self.assertEqual(p["sha256"], q["sha256"])
        self.assertEqual((p["performance_profile_marker_tokens"], q["performance_profile_marker_tokens"]), (0, 1))
        self.assertEqual(p["arguments"], q["arguments"])
        self.assertEqual(p["raw_arguments"] + 1, q["raw_arguments"])
        for args in (["g++", "-I/b/config", "-O2", "-c", "file"],
                     ["g++", "-I/b/config", "-O2", "-O2", "-DOTHER", "-c", "file"],
                     ["g++", "-O2", "-O2", "-I/b/config", "-c", "file"]):
            self.assertNotEqual(p["sha256"], o.project_argv([*args, o.PERFORMANCE_MARKER], y, "performance", need_choice=True)["sha256"])

    def test_argument_projection_rejects_conflicts_and_lto(self):
        for args in (["g++"], ["g++", "-Os", "-O2"], ["g++", "-O2", "-flto=4"],
                     ["g++", "-O2", o.OPT_TOKEN], ["g++", "-O2", o.TOKEN], ["g++", "-Og", "-O2"]):
            with self.subTest(args=args), self.assertRaises(a.Rejected):
                o.project_argv([*args, o.PERFORMANCE_MARKER], PurePosixPath("/tmp/a"), "performance", need_choice=True)

    def test_exact_performance_marker_projection_gate(self):
        x = PurePosixPath("/tmp/a")
        for profile, flag, tokens in (
            ("performance", "-O2", []),
            ("performance", "-O2", [o.PERFORMANCE_MARKER, o.PERFORMANCE_MARKER]),
            ("performance", "-O2", ["-D" + o.PERFORMANCE_MARKER_NAME]),
            ("performance", "-O2", ["-D" + o.PERFORMANCE_MARKER_NAME + "=0"]),
            ("performance", "-O2", ["-D", o.PERFORMANCE_MARKER_NAME + "=1"]),
            ("performance", "-O2", ["-U" + o.PERFORMANCE_MARKER_NAME, o.PERFORMANCE_MARKER]),
            ("size", "-Os", [o.PERFORMANCE_MARKER]),
            ("size", "-Os", ["-U" + o.PERFORMANCE_MARKER_NAME]),
        ):
            with self.subTest(profile=profile, tokens=tokens), self.assertRaisesRegex(a.Rejected, "marker"):
                o.project_argv(["g++", flag, *tokens, "-c", "file"], x, profile, need_choice=True)

    def test_projected_pair_requires_exact_marker_count_and_raw_count(self):
        for profile, key, value in (
            ("size", "performance_profile_marker_tokens", 1),
            ("performance", "performance_profile_marker_tokens", 0),
            ("performance", "performance_profile_marker_tokens", True),
            ("performance", "raw_arguments", 0),
        ):
            x, y = observed("size"), observed("performance")
            pair = x if profile == "size" else y
            pair["first_party_expanded_argv"][o.FIRST_PARTY[0]][key] = value
            with self.subTest(profile=profile, key=key, value=value):
                result = o.compare(x, y)
                self.assertEqual(result["status"], "FAIL")
                self.assertFalse(result[o.ARGV_CONTROL])

    def test_controlled_pair_reports_raw_deltas_without_promotion(self):
        c = o.compare(observed("size"), observed("performance"))
        self.assertEqual(c["status"], "PASS")
        self.assertEqual(c["app_bin_performance_minus_size_bytes"], len(b"performance") - len(b"size"))
        self.assertIn(a.PROJECT + ".bin", c["raw_artifact_differences"])
        self.assertIn("esp-idf/main/libmain.a", c["component_archive_differences"])
        self.assertEqual(c["target_timing"], "NOT RUN")
        self.assertEqual(c["profile_promotion"], "NOT APPROVED")

    def test_unexpected_config_or_generated_header_blocks(self):
        for where in ("config", "header"):
            x, y = observed("size"), observed("performance")
            if where == "config":
                y["config_values"]["CONFIG_OTHER_INPUT"] = "y"
            else:
                y["optimization_headers"][o.HEADER_PATHS[0]]["non_optimization_sha256"] = "changed"
            c = o.compare(x, y)
            self.assertEqual(c["status"], "FAIL")
            self.assertFalse(c["same_non_optimization_config_values"])

    def test_distinct_control_mutants_fail(self):
        changes = (
            ("same_generated_specs", ("reproducible_inputs", "specs/picolibc.specs", "raw")),
            ("same_link_response_path_view", ("reproducible_inputs", "toolchain/ldflags", "path_view_sha256")),
            ("same_structural_inputs", ("structure", "compile")),
            ("same_source_date_epoch", ("reproducible_profile", "source_date_epoch")),
            (o.ARGV_CONTROL, ("first_party_expanded_argv", o.FIRST_PARTY[0], "sha256")),
            ("same_direct_archive_inventory", ("component_archives",)),
        )
        for marker, keys in changes:
            x, y = observed("size"), observed("performance")
            node = y
            for key in keys[:-1]:
                node = node[key]
            node[keys[-1]] = {} if len(keys) == 1 else "changed"
            with self.subTest(marker=marker):
                c = o.compare(x, y)
                self.assertFalse(c[marker])
                self.assertEqual(c["status"], "FAIL")

    def test_mislabeled_pair_rejected(self):
        with self.assertRaises(a.Rejected):
            o.compare(observed("performance"), observed("size"))


if __name__ == "__main__":
    unittest.main()

