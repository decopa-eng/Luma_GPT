#!/usr/bin/env python3
"""Inert map and cache fixtures; no compiler, linker, archive extraction or IO to boards."""
import hashlib
import io
import json
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools" / "architecture_guard"))
import native_runtime_archives as a

INSTALL = "/home/fixture/.espressif/tools/xtensa-esp-elf/esp-15.2.0_20251204"
LIBC = "xtensa-esp-elf/xtensa-esp-elf/lib/picolibc/esp32/libc.a"
LIBGCC = "xtensa-esp-elf/lib/gcc/xtensa-esp-elf/15.2.0/esp32/libgcc.a"
LIBM = "xtensa-esp-elf/xtensa-esp-elf/lib/picolibc/esp32/libm.a"
ALIAS = "xtensa-esp-elf/lib/gcc/xtensa-esp-elf/15.2.0/../../../../xtensa-esp-elf/lib/picolibc/esp32/libc.a"


def map_text(*rows):
    return (a.MAP_START + "\n" + "\n".join(rows) + "\n" + a.MAP_END + "\n").encode()


def sample_map():
    return map_text("LOAD " + INSTALL + "/" + LIBC,
                    "LOAD " + INSTALL + "/" + LIBGCC,
                    " .literal.f 0x40080000 0x08 " + INSTALL + "/" + ALIAS + "(memcpy.o)",
                    " .text.foo",
                    "  0x40080008 0x10 " + INSTALL + "/" + LIBGCC + "(_udivdi3.o)",
                    " .text.zero 0x40080018 0x00 " + INSTALL + "/" + LIBGCC + "(zero.o)")


class MapTests(unittest.TestCase):
    def test_gnu_load_and_owner_rows(self):
        result = a.observe_map(sample_map(), INSTALL)
        self.assertEqual(set(result["archives"]), {LIBC, LIBGCC})
        x, y = result["archives"][LIBC], result["archives"][LIBGCC]
        self.assertEqual(x["map_aliases"], sorted((INSTALL + "/" + LIBC, INSTALL + "/" + ALIAS)))
        self.assertEqual((x["load_rows"], x["nonzero_input_section_rows"], x["member_names"]), (1, 1, ["memcpy.o"]))
        self.assertEqual((y["load_rows"], y["nonzero_input_section_rows"], y["member_names"]), (1, 1, ["_udivdi3.o"]))
        self.assertEqual(a.representative(result)["status"], "PASS")

    def test_discarded_prelude_cross_reference_ignored(self):
        raw = (f"Archive member included\n{INSTALL}/{LIBM}(old.o)\nDiscarded input sections\n"
               f" .text.old 0x40000000 0x20 {INSTALL}/{LIBM}(old.o)\n").encode() + sample_map()
        raw += f"LOAD {INSTALL}/{LIBM}\n .text.old 0x40000000 0x20 {INSTALL}/{LIBM}(old.o)\n".encode()
        self.assertNotIn(LIBM, a.observe_map(raw, INSTALL)["archives"])

    def test_unrelated_component_and_startfile_ignored(self):
        result = a.observe_map(map_text("LOAD esp-idf/driver/libdriver.a",
                                        "LOAD " + INSTALL + "/xtensa-esp-elf/lib/crt0.o",
                                        " .text.driver 0x40080000 0x10 esp-idf/driver/libdriver.a(driver.o)"), INSTALL)
        self.assertEqual(result, {"archives": {}, "unresolved_standard_runtime_references": []})

    def test_relative_and_external_runtime_fail_closed(self):
        for ref in ("libc.a", "relative/libgcc.a", "/usr/lib/libm.a", "/outside/libstdc++.a"):
            with self.subTest(ref=ref):
                raw = sample_map().replace(a.MAP_END.encode(), ("LOAD " + ref + "\n" + a.MAP_END).encode())
                result = a.observe_map(raw, INSTALL)
                self.assertEqual(result["unresolved_standard_runtime_references"], [ref])
                self.assertEqual(a.representative(result)["status"], "INCOMPLETE_OR_FAIL")

    def test_only_loads_are_not_representative(self):
        result = a.observe_map(map_text("LOAD " + INSTALL + "/" + LIBC,
                                        "LOAD " + INSTALL + "/" + LIBGCC), INSTALL)
        self.assertEqual(a.representative(result)["representative_nonzero_address_owned_rows"], 0)
        self.assertEqual(a.representative(result)["status"], "INCOMPLETE_OR_FAIL")

    def test_zero_address_binding_not_representative(self):
        result = a.observe_map(map_text("LOAD " + INSTALL + "/" + LIBC,
                                        "LOAD " + INSTALL + "/" + LIBGCC,
                                        " .debug_info 0x0 0x20 " + INSTALL + "/" + LIBGCC + "(debug.o)"), INSTALL)
        item = result["archives"][LIBGCC]
        self.assertEqual(item["nonzero_input_section_rows"], 1)
        self.assertEqual(item["nonzero_address_input_section_rows"], 0)
        self.assertEqual(a.representative(result)["status"], "INCOMPLETE_OR_FAIL")

    def test_newlib_path_not_accepted_as_picolibc(self):
        raw = sample_map().replace(b"picolibc/", b"newlib/")
        self.assertFalse(a.representative(a.observe_map(raw, INSTALL))["picolibc_libc_visible"])
        self.assertEqual(a.representative(a.observe_map(raw, INSTALL))["status"], "INCOMPLETE_OR_FAIL")

    def test_unsupported_quoted_runtime_load_rejected(self):
        with self.assertRaisesRegex(a.Rejected, "unsupported runtime archive LOAD"):
            a.observe_map(map_text(f'LOAD "{INSTALL}/{LIBC}"'), INSTALL)

    def test_orphan_owner_rejected(self):
        with self.assertRaisesRegex(a.Rejected, "missing input-section name"):
            a.observe_map(map_text(f"  0x40080000 0x4 {INSTALL}/{LIBC}(orphan.o)"), INSTALL)

    def test_unsupported_runtime_owner_rejected(self):
        with self.assertRaisesRegex(a.Rejected, "unsupported runtime archive ownership"):
            a.observe_map(map_text(f" .text.f 0x40080000 size?? {INSTALL}/{LIBC}(malformed.o)"), INSTALL)

    def test_path_escape_and_unsafe_component(self):
        for ref in (INSTALL + "/x/../../libc.a", INSTALL + "/../libgcc.a", INSTALL + "/x//libc.a",
                    INSTALL + "/x\\y/libc.a"):
            with self.subTest(ref=ref), self.assertRaises(a.Rejected):
                a.normalized_reference(ref, INSTALL)
        self.assertIsNone(a.normalized_reference(INSTALL + "-foreign/" + LIBC, INSTALL))

    def test_map_boundary_and_size_rejections(self):
        for raw in (b"", b"no boundary\n", (a.MAP_START + "\n" + a.MAP_START).encode(),
                    (a.MAP_START + "\n" + a.MAP_END + "\n" + a.MAP_END).encode()):
            with self.subTest(raw=raw), self.assertRaises(a.Rejected):
                a.observe_map(raw, INSTALL)
        with patch.object(a, "MAX_MAP", 8), self.assertRaisesRegex(a.Rejected, "map size"):
            a.observe_map(sample_map(), INSTALL)
        with patch.object(a, "MAX_ROWS", 1), self.assertRaisesRegex(a.Rejected, "row limit"):
            a.observe_map(sample_map(), INSTALL)

    def test_archive_owner_alias_caps(self):
        for cap, message in (("MAX_ARCHIVES", "archive count"), ("MAX_ALIASES", "alias count"),
                             ("MAX_OWNERS", "member count/name")):
            with self.subTest(cap=cap), patch.object(a, cap, 1), self.assertRaisesRegex(a.Rejected, message):
                a.observe_map(sample_map(), INSTALL)


class InstalledCacheTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="luma-archive-fixture-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.files = {LIBC: b"not executable libc archive fixture", LIBGCC: b"inert libgcc fixture",
                      a.DRIVER: b"inert driver fixture"}
        self.install = self.root / "tools" / "xtensa-esp-elf" / a.XTENSA_SUPPORT_VERSION
        for name, data in self.files.items():
            path = self.install / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        cache = self.root / "dist" / "fixture.tar.xz"
        cache.parent.mkdir()
        with tarfile.open(cache, "w:xz") as out:
            for name, data in self.files.items():
                member = tarfile.TarInfo(name)
                member.size = len(data)
                out.addfile(member, io.BytesIO(data))
        self.cache = cache
        self.spec = {"name": "xtensa-esp-elf", "version": a.XTENSA_SUPPORT_VERSION,
                     "file": cache.name, "bytes": cache.stat().st_size,
                     "sha256": hashlib.sha256(cache.read_bytes()).hexdigest(), "strip": 0, "required": True}
        self.observed = a.observe_map(sample_map(), INSTALL)
        self.driver_digest = hashlib.sha256(self.files[a.DRIVER]).hexdigest()

    def inspect(self):
        return a.inspect_package(self.root, self.spec, tuple(self.observed["archives"]) + (a.DRIVER,), allow_absent=True)

    def test_actual_inert_cache_comparison(self):
        record = self.inspect()
        result = a.bind_archive_matches(self.observed, record, self.driver_digest)
        self.assertEqual((result["status"], result["matched_archive_paths"], result["observed_archive_paths"]), ("PASS", 2, 2))
        self.assertEqual(result["driver_receipt_archive_binding"], "PASS")

    def test_installed_bytes_mismatch_and_missing(self):
        (self.install / LIBC).write_bytes(b"changed")
        (self.install / LIBGCC).unlink()
        result = a.bind_archive_matches(self.observed, self.inspect(), self.driver_digest)
        self.assertEqual(result["status"], "INCOMPLETE_OR_FAIL")
        self.assertEqual(result["matched_archive_paths"], 0)

    def test_cache_mismatch(self):
        self.spec["sha256"] = "0" * 64
        result = a.bind_archive_matches(self.observed, self.inspect(), self.driver_digest)
        self.assertEqual(result["status"], "INCOMPLETE_OR_FAIL")

    def test_driver_receipt_digest_mismatch(self):
        result = a.bind_archive_matches(self.observed, self.inspect(), "f" * 64)
        self.assertEqual(result["driver_receipt_archive_binding"], "INCOMPLETE_OR_FAIL")
        self.assertEqual(result["status"], "INCOMPLETE_OR_FAIL")

    def test_absent_archive_member_not_inferred(self):
        self.observed["archives"][LIBM] = {"map_aliases": [INSTALL + "/" + LIBM]}
        path = self.install / LIBM
        path.write_bytes(self.files[LIBC])  # same body does not prove a different archive path existed
        result = a.bind_archive_matches(self.observed, self.inspect(), self.driver_digest)
        self.assertEqual(result["status"], "INCOMPLETE_OR_FAIL")
        self.assertEqual(result["matched_archive_paths"], 2)

    def test_missing_observation_inventory_rejected(self):
        record = self.inspect()
        del record["selected_files"][LIBC]
        with self.assertRaisesRegex(a.Rejected, "inventory mismatch"):
            a.bind_archive_matches(self.observed, record, self.driver_digest)

    def test_valid_internal_alias_and_missing_parent_rejection(self):
        self.assertEqual(a.verify_alias(self.install, self.install.as_posix() + "/" + ALIAS, LIBC), self.install / LIBC)
        bad_alias = self.install.as_posix() + "/missing/../" + LIBC
        with self.assertRaisesRegex(a.Rejected, "missing/symlink directory"):
            a.verify_alias(self.install, bad_alias, LIBC)


class ReceiptBindingTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="luma-archive-receipt-fixture-")
        self.addCleanup(temporary.cleanup)
        base = Path(temporary.name).resolve()
        self.root, self.build, self.sdk, self.tools_root = tuple(base / x for x in ("source", "esp32", "sdk", "tools"))
        for p in (self.root, self.build, self.sdk, self.tools_root):
            p.mkdir()
        self.config = (b'CONFIG_IDF_TARGET="esp32"\nCONFIG_IDF_TARGET_ESP32=y\n'
                       b'CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y\nCONFIG_COMPILER_OPTIMIZATION_SIZE=y\nCONFIG_LIBC_PICOLIBC=y\n'
                       b'CONFIG_PARTITION_TABLE_CUSTOM=y\nCONFIG_PARTITION_TABLE_MD5=y\n'
                       b'CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"\n'
                       b'CONFIG_PARTITION_TABLE_OFFSET=0xe000\nCONFIG_ESP_MAIN_TASK_STACK_SIZE=8192\n'
                       b'CONFIG_ESP32_REV_MIN_FULL=300\nCONFIG_ESP_REV_MIN_FULL=300\nCONFIG_ESP_REV_MAX_FULL=399\n')
        self.raw = {a.PROJECT + ".map": sample_map(), a.PROJECT + ".elf": b"inert elf bytes",
                    "toolchain/ldflags": b"inert response file", "sdkconfig": self.config}
        for name, content in self.raw.items():
            p = self.build / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(content)
        self.receipt = {"sdk_checkout": {"commit": a.SDK_COMMIT, "tree": a.SDK_TREE},
                        "sha256": {name: a.sha(content) for name, content in self.raw.items()},
                        "resolved_min_revision": 300, "resolved_max_revision": 399}

    def audit(self, *, wrong_hash=False):
        raw = json.dumps(self.receipt).encode()
        (self.build / "qualification_audit.json").write_bytes(raw)
        flat = {"sha256": {"qualification_audit.json": "0" * 64 if wrong_hash else a.sha(raw)}}
        with patch.object(a, "audit_dependencies", return_value=flat):
            return a.audit(self.root, self.build, self.sdk, self.tools_root, "1" * 40)

    def test_flat_receipt_hash_mismatch(self):
        with self.assertRaisesRegex(a.Rejected, "receipt digest mismatch"):
            self.audit(wrong_hash=True)

    def test_sdk_tree_mismatch(self):
        self.receipt["sdk_checkout"]["tree"] = "2" * 40
        with self.assertRaisesRegex(a.Rejected, "pinned SDK receipt identity"):
            self.audit()

    def test_map_or_ldflags_tampering_rejected(self):
        for name in (a.PROJECT + ".map", a.PROJECT + ".elf", "toolchain/ldflags", "sdkconfig"):
            with self.subTest(name=name):
                p = self.build / name
                p.write_bytes(self.raw[name] + b"changed")
                with self.assertRaisesRegex(a.Rejected, "canonical linked artifact digest"):
                    self.audit()
                p.write_bytes(self.raw[name])

    def test_alternate_newlib_configuration_rejected(self):
        newlib = self.config.replace(b"CONFIG_LIBC_PICOLIBC=y", b"CONFIG_LIBC_NEWLIB=y")
        (self.build / "sdkconfig").write_bytes(newlib)
        self.receipt["sha256"]["sdkconfig"] = a.sha(newlib)
        with self.assertRaisesRegex(ValueError, "CONFIG_LIBC_PICOLIBC"):
            self.audit()


if __name__ == "__main__":
    unittest.main(verbosity=2)
