"""Static and inert fixture validation; no real SDK compiler or firmware execution."""
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
import audit_qualification as a
import run_libc_comparison as c


def config(libc):
    return (f'CONFIG_IDF_TARGET="esp32"\nCONFIG_IDF_TARGET_ESP32=y\n'
            f'CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y\nCONFIG_COMPILER_OPTIMIZATION_SIZE=y\nCONFIG_LIBC_{libc.upper()}=y\n'
            'CONFIG_PARTITION_TABLE_CUSTOM=y\nCONFIG_PARTITION_TABLE_MD5=y\n'
            'CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"\n'
            'CONFIG_PARTITION_TABLE_OFFSET=0xe000\nCONFIG_ESP_MAIN_TASK_STACK_SIZE=8192\n'
            'CONFIG_ESP32_REV_MIN_FULL=300\nCONFIG_ESP_REV_MIN_FULL=300\nCONFIG_ESP_REV_MAX_FULL=399\n').encode()


def newlib_fields():
    fields = {k: 4 for k in c.NEWLIB_KEYS}
    fields.update(c.NEWLIB_FIXED)
    fields.update(sizeof_timespec=16, alignof_timespec=8, offsetof_timespec_sec=0,
                  offsetof_timespec_nsec=8, sizeof_timespec_sec=8, sizeof_timespec_nsec=4,
                  time_t_signed=1, off_t_signed=1, sizeof_time_t=8, sizeof_double=8)
    return fields


def read_record(fields=None, *, section=c.NEWLIB_SECTION, flags=2, relocation=False, size=160, mixed=False):
    fields = newlib_fields() if fields is None else fields
    raw = struct.pack("<40I", *(fields[k] for k in c.NEWLIB_KEYS))
    secs = [types.SimpleNamespace(name=section, kind=1, flags=flags, size=size, offset=0)]
    if mixed:
        secs.append(types.SimpleNamespace(name=c.ABI_SECTION))
    elf = types.SimpleNamespace(sections=secs, relocations=[types.SimpleNamespace(section=0)] if relocation else [])
    return c.read_newlib_record(raw, elf)


class LibcComparisonTests(unittest.TestCase):
    def test_default_profile_is_canonical_and_newlib_explicit(self):
        self.assertEqual(a.verify_config(config("picolibc"), "esp32"), (300, 399))
        self.assertEqual(a.verify_config(config("newlib"), "esp32", libc="newlib"), (300, 399))
        for raw, profile in ((config("newlib"), "picolibc"), (config("picolibc"), "newlib")):
            with self.assertRaisesRegex(a.Rejected, "config mismatch: CONFIG_LIBC"):
                a.verify_config(raw, "esp32", libc=profile)
        with self.assertRaisesRegex(a.Rejected, "unknown qualification libc"):
            a.verify_config(config("newlib"), "esp32", libc="fallback")

    def test_mixed_libc_or_nano_rejected(self):
        for profile, opposite in (("newlib", "PICOLIBC"), ("picolibc", "NEWLIB")):
            with self.assertRaisesRegex(a.Rejected, "mixed libc selection"):
                a.verify_config(config(profile) + f"CONFIG_LIBC_{opposite}=y\n".encode(), "esp32", libc=profile)
        with self.assertRaisesRegex(a.Rejected, "Newlib nano"):
            a.verify_config(config("newlib") + b"CONFIG_LIBC_NEWLIB_NANO_FORMAT=y\n", "esp32", libc="newlib")

    def test_separate_defaults_and_revision_suffix(self):
        f = ROOT / "firmware"
        canonical = (f / "sdkconfig.defaults").read_bytes()
        self.assertEqual(canonical.count(b"CONFIG_LIBC_PICOLIBC=y"), 1)
        self.assertEqual((f / "sdkconfig.defaults.newlib").read_bytes(),
                         canonical.replace(b"CONFIG_LIBC_PICOLIBC=y", b"CONFIG_LIBC_NEWLIB=y"))
        self.assertEqual((f / "sdkconfig.defaults.newlib.esp32").read_bytes(), (f / "sdkconfig.defaults.esp32").read_bytes())
        cmake = (f / "CMakeLists.txt").read_text()
        self.assertIn('if(NOT DEFINED LUMA_QUALIFICATION_LIBC)', cmake)
        self.assertIn('set(LUMA_QUALIFICATION_LIBC "picolibc")', cmake)
        self.assertIn('elseif(LUMA_QUALIFICATION_LIBC STREQUAL "newlib")', cmake)
        self.assertIn('message(FATAL_ERROR "Unknown qualification libc profile; no fallback")', cmake)

    def test_abi_source_record_shape_and_unevaluated_calls(self):
        src = (ROOT / c.NEWLIB_SOURCE).read_text()
        self.assertIn("#include <newlib.h>", src)
        self.assertIn("defined(__PICOLIBC__)", src)
        self.assertIn("__NEWLIB__ == 4 && __NEWLIB_MINOR__ == 5 &&", src)
        self.assertIn("__NEWLIB_PATCHLEVEL__ == 0", src)
        self.assertIn('[[' + 'gnu::used, gnu::section("' + c.NEWLIB_SECTION + '")', src)
        body = src.split("abi_words[] = {", 1)[1].split("};", 1)[0]
        self.assertEqual(tuple(re.findall(r"// ([a-zA-Z0-9_]+)$", body, flags=re.M)), c.NEWLIB_KEYS)
        self.assertEqual(src.count("static_assert(std::is_same_v<"), 14)
        self.assertIn("sizeof(abi_words) == 160", src)
        entry = (ROOT / "firmware/main/qualification_main.cpp").read_text()
        self.assertIn('#if defined(LUMA_QUALIFICATION_NEWLIB)\n#include "qualification_sdk_abi_newlib.inc"\n#else\n#include "qualification_sdk_abi.inc"\n#endif', entry)

    def test_valid_newlib_record(self):
        record = read_record()
        self.assertEqual(record["bytes"], 160)
        self.assertEqual(record["fields"]["newlib_major"], 4)
        self.assertEqual(record["runtime_equivalence"], "NOT ATTESTED")

    def test_invalid_newlib_record_section_rejected(self):
        for args, message in (({"section": c.ABI_SECTION}, "unique Newlib"),
                              ({"mixed": True}, "unique Newlib"),
                              ({"flags": 3}, "immutable"), ({"size": 156}, "immutable"),
                              ({"relocation": True}, "relocations")):
            with self.subTest(args=args), self.assertRaisesRegex(a.Rejected, message):
                read_record(**args)

    def test_invalid_newlib_record_fields_rejected(self):
        for key, value, message in (("magic", 0x4c414249, "identity"), ("newlib_patch", 1, "identity"),
                                    ("newlib_profile", 0, "identity"), ("time_t_signed", 2, "boolean"),
                                    ("sizeof_time_t", 0, "size"), ("alignof_timespec", 3, "alignment"),
                                    ("offsetof_timespec_nsec", 16, "field range")):
            fields = newlib_fields(); fields[key] = value
            with self.subTest(key=key), self.assertRaisesRegex(a.Rejected, message):
                read_record(fields)

    def test_comparison_observes_differences_not_equivalence(self):
        nf = newlib_fields()
        pf = {k: nf[k] for k in c.ABI_KEYS[9:]}; pf["sizeof_fpos_t"] = 8
        def profile(name, fields, size):
            return {"libc": name, "abi_object_record": {"fields": fields},
                    "compile": {"same": True}, "partitions": {}, "partition_csv_sha256": "x",
                    "reference_revision_range": [300, 399], "structural_image": {"bytes": size},
                    "placement": {"bootloader_bytes": 12}, "config_values": {"libc": name}}
        p, n = profile("picolibc", pf, 100), profile("newlib", nf, 120)
        got = c.compare_profiles(p, n)
        self.assertEqual(got["different_layout_fields"], {"sizeof_fpos_t": {"picolibc": 8, "newlib": 4}})
        self.assertEqual(got["unsigned_qualification_app_delta_newlib_minus_picolibc_bytes"], 20)
        self.assertEqual(got["comparable_layout_fields"], 31)
        self.assertEqual(got["runtime_or_binary_abi_equivalence"], "NOT ATTESTED")
        n["compile"] = {"same": False}
        with self.assertRaisesRegex(a.Rejected, "comparison mismatch: compile"):
            c.compare_profiles(p, n)

    def test_compile_marker_explicit_not_inferred(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d).resolve()
            main = root / "firmware/main"; main.mkdir(parents=True)
            compiler = root / "xtensa-esp32-elf-g++"; compiler.write_bytes(b"inert")
            rows = []
            for name in ("qualification_main.cpp", "qualification_core.cpp"):
                path = main / name; path.write_text("// fixture\n")
                rows.append({"directory": str(root), "file": str(path),
                             "arguments": [str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                                           "-DLUMA_QUALIFICATION_ONLY=1", "-c", str(path)]})
            def raw(): return json.dumps(rows).encode()
            self.assertEqual(a.verify_compiles(raw(), "esp32", root)["translation_units"], 2)
            with self.assertRaisesRegex(a.Rejected, "libc compile profile marker"):
                a.verify_compiles(raw(), "esp32", root, libc="newlib")
            for row in rows:
                row["arguments"].insert(-2, "-DLUMA_QUALIFICATION_NEWLIB=1")
            self.assertEqual(a.verify_compiles(raw(), "esp32", root, libc="newlib")["translation_units"], 2)
            with self.assertRaisesRegex(a.Rejected, "libc compile profile marker"):
                a.verify_compiles(raw(), "esp32", root)

    def test_inert_preflight_observes_explicit_header_and_archive(self):
        with tempfile.TemporaryDirectory() as d:
            tools = Path(d).resolve()
            pkg = tools / "tools/xtensa-esp-elf/esp-15.2.0_20251204/xtensa-esp-elf"
            compiler = pkg / "bin/xtensa-esp32-elf-g++"; compiler.parent.mkdir(parents=True); compiler.write_bytes(b"inert")
            archive = pkg / "libc.a"; archive.write_bytes(b"!<arch>\n" + b"fixture")
            macros = '#define __NEWLIB__ 4\n#define __NEWLIB_MINOR__ 5\n#define __NEWLIB_PATCHLEVEL__ 0\n#define _NEWLIB_VERSION "4.5.0"\n'
            def replies(text=macros, archive_name=str(archive)):
                return [subprocess.CompletedProcess([], 0, text, ""),
                        subprocess.CompletedProcess([], 0, archive_name + "\n", "")]
            env = {"IDF_TOOLS_PATH": str(tools), "PATH": str(compiler.parent)}
            with patch.object(c.shutil, "which", return_value=str(compiler)), patch.object(c.subprocess, "run", side_effect=replies()) as spy:
                observed = c.preflight_newlib(env)
                self.assertEqual(observed["status"], "PASS")
                self.assertEqual(spy.call_count, 2)
                self.assertIn("-E", spy.call_args_list[0].args[0])
                self.assertIn("-print-file-name=libc.a", spy.call_args_list[1].args[0])
            for text, file, message in ((macros + '#define __PICOLIBC__ 1\n', str(archive), "header identity"),
                                        (macros, "libc.a", "not found")):
                with patch.object(c.shutil, "which", return_value=str(compiler)), patch.object(c.subprocess, "run", side_effect=replies(text, file)), self.assertRaisesRegex(a.Rejected, message):
                    c.preflight_newlib(env)

    def test_incomplete_newlib_preflight_keeps_canonical_step(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d).resolve(); sdk = root / "sdk"; sdk.mkdir(); source = root / "source"; source.mkdir()
            out = root / "results"; commit = "1" * 40
            src_id = {"commit": commit, "tree": "2" * 40}
            sdk_id = {"commit": c.CANDIDATE, "tree": c.SDK_TREE}
            def identity(path, sha): return src_id if path == source else sdk_id
            with patch.object(c, "ROOT", source), patch.object(c.sys, "platform", "linux"), patch.dict(os.environ, {"IDF_PATH": str(sdk)}), \
                 patch.object(c, "verify_checkout", side_effect=identity), patch.object(c, "preflight_newlib", side_effect=a.Rejected("fixture unavailable")), \
                 patch.object(c, "profile_build", return_value={"status": "PASS", "returncode": 0}) as run:
                self.assertEqual(c.main(["--source-commit", commit, "--output", str(out)]), 1)
            run.assert_called_once()
            self.assertEqual(run.call_args.args[3], "picolibc")
            result = json.loads((out / "libc_comparison.json").read_text())
            self.assertEqual(result["profiles"]["picolibc"]["status"], "PASS")
            self.assertEqual(result["profiles"]["newlib"]["status"], "NOT RUN")
            self.assertEqual(result["newlib_preflight"]["status"], "INCOMPLETE")
            self.assertEqual(result["status"], "FAIL")


if __name__ == "__main__":
    unittest.main()
