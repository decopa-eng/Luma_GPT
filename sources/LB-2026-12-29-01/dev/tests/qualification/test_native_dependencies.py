"""Inert, synthetic Ninja-v4 fixtures. Never execute a compiler or build tool."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
GUARD = Path(__file__).resolve().parents[2] / "tools/architecture_guard/native_dependencies.py"
sys.path.insert(0, str(GUARD.parent))
from native_dependencies import Rejected, audit, parse_dependencies

COMMIT = "a" * 40
TREE = "b" * 40
NAMES = ("qualification_core.cpp", "qualification_main.cpp")
BASE_TIME = 1_700_000_000_000_000_000
HEADER = b"# ninjadeps\n\x04\x00\x00\x00"


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def path_record(name, node_id):
    raw = name.encode("utf-8")
    body = raw + b"\0" * (-len(raw) % 4) + struct.pack("<I", 0xffffffff - node_id)
    return struct.pack("<I", len(body)) + body


def dependency_record(output_id, timestamp, ids):
    body = struct.pack("<Iq", output_id, timestamp) + b"".join(struct.pack("<I", i) for i in ids)
    return struct.pack("<I", 0x80000000 | len(body)) + body


class FormatFixtures(unittest.TestCase):
    def test_valid_latest_record(self):
        raw = (HEADER + path_record("obj", 0) + path_record("one", 1) + path_record("two", 2)
               + dependency_record(0, 17, [1]) + dependency_record(0, 23, [1, 2]))
        self.assertEqual(parse_dependencies(raw), {"obj": (23, ("one", "two"))})

    def test_wrong_version_and_truncation(self):
        raw = HEADER + path_record("obj", 0) + dependency_record(0, 17, [])
        for damaged in (b"# ninjadeps\n\x03\x00\x00\x00" + raw[len(HEADER):],
                        raw[:-1], raw + b"X", HEADER):
            with self.subTest(damaged=damaged), self.assertRaises(Rejected):
                parse_dependencies(damaged)

    def test_invalid_record_size_checksum_and_path(self):
        for damaged in (HEADER + struct.pack("<I", 0),
                        HEADER + struct.pack("<I", 1 << 19) + b"X" * (1 << 19),
                        HEADER + path_record("obj", 1),
                        HEADER + path_record("one\0two", 0),
                        HEADER + path_record("one\ntwo", 0),
                        HEADER + path_record("obj", 0) + path_record("obj", 1)):
            with self.subTest(length=len(damaged)), self.assertRaises(Rejected):
                parse_dependencies(damaged)

    def test_invalid_index_or_timestamp(self):
        base = HEADER + path_record("obj", 0)
        for damaged in (dependency_record(1, 17, []), dependency_record(0, 17, [1]),
                        dependency_record(0, 0, []), dependency_record(0, -1, [])):
            with self.subTest(damaged=damaged), self.assertRaises(Rejected):
                parse_dependencies(base + damaged)


class AuditFixtures(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name).resolve()
        self.root = self.base / "source"
        self.build = self.base / "esp32"
        self.headers = [self.root / "firmware/components/contracts/include/luma/contracts/public.hpp",
                        self.root / "firmware/main/qualification_core.hpp",
                        self.root / "firmware/main/qualification_portable_headers.hpp",
                        self.root / "firmware/main/private.hpp"]
        for path in self.headers:
            self.write(path, b"// inert header\n", BASE_TIME)
        self.vendor = self.base / "sdk/inert.hpp"
        self.write(self.vendor, b"// inert vendor header\n", BASE_TIME)
        self.compiler = self.base / "sdk/xtensa-esp32-elf-g++"
        self.write(self.compiler, b"NOT AN EXECUTABLE", BASE_TIME)
        self.response = self.build / "toolchain/cxxflags"
        self.write(self.response, b"-std=gnu++26\n", BASE_TIME)
        self.sources, self.targets, self.rows = [], [], []
        self.output_dir = "esp-idf/main/CMakeFiles/__idf_main.dir/"
        for name in NAMES:
            source = self.root / "firmware/main" / name
            self.write(source, b"// inert source\n", BASE_TIME)
            self.sources.append(source)
            relative = self.output_dir + name + ".obj"
            target = self.build / relative
            self.write(target, b"NOT AN OBJECT", BASE_TIME + 10_000_000_000)
            self.targets.append(target)
            self.rows.append({"directory": str(self.build), "file": str(source),
                              "output": relative, "arguments": [str(self.compiler),
                              "@toolchain/cxxflags", "-std=c++20", "-Os", "-fno-rtti",
                              "-fno-exceptions", "-DLUMA_QUALIFICATION_ONLY=1", "-c",
                              str(source), "-o", relative]})
        self.db_path = self.build / "compile_commands.json"
        self.receipt_path = self.build / "qualification_audit.json"
        self.receipt = {"schema": 1, "kind": "qualification-output-structural-audit-only",
                        "target": "esp32", "active_product_target": True,
                        "product_qualification": "NOT RUN", "reference_board_qualification": "NOT RUN",
                        "flash_authorized": False, "source_checkout": {"commit": COMMIT, "tree": TREE},
                        "compile": {"compiler_sha256": {str(self.compiler): digest(self.compiler.read_bytes())},
                                    "source_sha256": {str(p.relative_to(self.root)): digest(p.read_bytes()) for p in self.sources},
                                    "translation_units": 2},
                        "sha256": {"toolchain/cxxflags": digest(self.response.read_bytes())}}
        self.write_db()
        self.deps_path = self.build / ".ninja_deps"
        self.closures = [[self.sources[0], self.headers[1], self.vendor],
                         [self.sources[1], *self.headers, self.vendor]]
        self.write_deps()

    @staticmethod
    def write(path, raw, timestamp):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(raw)
        os.utime(path, ns=(timestamp, timestamp))

    def write_receipt(self):
        self.receipt_path.write_text(json.dumps(self.receipt), encoding="utf-8")

    def write_db(self):
        raw = json.dumps(self.rows).encode("utf-8")
        self.db_path.write_bytes(raw)
        self.receipt["sha256"]["compile_commands.json"] = digest(raw)
        self.write_receipt()

    def write_deps(self, *, timestamp_delta=0, absolute_output=False, ambiguous=False):
        names = []
        edges = []
        for target, deps in zip(self.targets, self.closures):
            out = str(target) if absolute_output else target.relative_to(self.build).as_posix()
            names.append(out)
            for p in deps:
                if str(p) not in names:
                    names.append(str(p))
            edges.append((out, target.stat().st_mtime_ns + timestamp_delta, [str(p) for p in deps]))
            if ambiguous:
                names.append(str(target))
                edges.append((str(target), target.stat().st_mtime_ns, [str(p) for p in deps]))
        raw = HEADER + b"".join(path_record(name, i) for i, name in enumerate(names))
        raw += b"".join(dependency_record(names.index(out), age, [names.index(d) for d in deps])
                        for out, age, deps in edges)
        self.deps_path.write_bytes(raw)

    def check(self):
        return audit(self.root, self.build, COMMIT)

    def snapshot(self):
        return {p.relative_to(self.base).as_posix(): (digest(p.read_bytes()), p.stat().st_mtime_ns)
                for p in self.base.rglob("*") if p.is_file()}

    def test_read_only_report_and_scope(self):
        before = self.snapshot()
        report = self.check()
        self.assertEqual(self.snapshot(), before)
        self.assertEqual(report["public_headers"], 1)
        self.assertEqual(report["app_private_headers_including_probe"], 3)
        self.assertEqual([tu["first_party_headers"] for tu in report["translation_units"]], [1, 4])
        self.assertEqual(set(report["header_sha256"]), {p.relative_to(self.root).as_posix() for p in self.headers})
        self.assertEqual(report["sha256"][".ninja_deps"], digest(self.deps_path.read_bytes()))
        self.assertEqual(report["direct_include_edges"], "NOT RUN")
        self.assertEqual(report["native_sdk_api_probe_sha256"], {})
        self.assertEqual(report["native_sdk_api_declaration_coverage"], "NOT ATTESTED")
        self.assertEqual(report["link_or_runtime_coverage"], "NOT ATTESTED")
        self.assertEqual(report["product_qualification"], "NOT RUN")
        self.assertFalse(report["flash_authorized"])

    def cli(self):
        # Invoke only the read-only Python reader, never an artifact or compiler.
        return subprocess.run([sys.executable, str(GUARD), "--root", str(self.root),
                               "--build", str(self.build), "--source-commit", COMMIT],
                              check=False, capture_output=True, text=True)

    def test_cli_success_is_json_and_read_only(self):
        before = self.snapshot()
        result = self.cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr, "")
        self.assertEqual(json.loads(result.stdout), self.check())
        self.assertEqual(self.snapshot(), before)

    def test_cli_failure_does_not_report_success(self):
        self.deps_path.write_bytes(HEADER + b"X")
        before = self.snapshot()
        result = self.cli()
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout, "")
        self.assertIn("native dependency audit FAIL:", result.stderr)
        self.assertEqual(self.snapshot(), before)

    def test_absolute_output(self):
        self.write_deps(absolute_output=True)
        self.assertEqual(len(self.check()["translation_units"]), 2)

    def test_sdk_api_probe_is_separate_from_headers(self):
        probe = self.root / "firmware/main/qualification_sdk_apis.inc"
        self.write(probe, b"// inert native-only probe", BASE_TIME)
        self.closures[1].append(probe)
        self.write_deps()
        report = self.check()
        rel = probe.relative_to(self.root).as_posix()
        self.assertEqual(report["app_private_headers_including_probe"], 3)
        self.assertEqual([tu["first_party_headers"] for tu in report["translation_units"]], [1, 4])
        self.assertEqual(report["translation_units"][0]["native_sdk_api_probe_dependencies"], [])
        self.assertEqual(report["translation_units"][1]["native_sdk_api_probe_dependencies"], [rel])
        self.assertEqual(report["native_sdk_api_probe_sha256"], {rel: digest(probe.read_bytes())})
        self.assertEqual(report["native_sdk_api_declaration_coverage"], "NOT ATTESTED")

    def test_existing_sdk_api_probe_missing_from_entry(self):
        probe = self.root / "firmware/main/qualification_sdk_apis.inc"
        self.write(probe, b"// inert native-only probe", BASE_TIME)
        with self.assertRaisesRegex(Rejected, "SDK API probe dependency missing"):
            self.check()

    def test_sdk_api_probe_not_allowed_for_core(self):
        probe = self.root / "firmware/main/qualification_sdk_apis.inc"
        self.write(probe, b"// inert native-only probe", BASE_TIME)
        self.closures[0].append(probe)
        self.closures[1].append(probe)
        self.write_deps()
        with self.assertRaisesRegex(Rejected, "unexpected first-party dependency"):
            self.check()

    def test_sdk_abi_probe_is_separate_from_api_and_portable_headers(self):
        api = self.root / "firmware/main/qualification_sdk_apis.inc"
        abi = self.root / "firmware/main/qualification_sdk_abi.inc"
        for probe in api, abi:
            self.write(probe, b"// inert independently observed probe", BASE_TIME)
            self.closures[1].append(probe)
        self.write_deps()
        report = self.check()
        api_rel, abi_rel = [p.relative_to(self.root).as_posix() for p in (api, abi)]
        self.assertEqual(report["app_private_headers_including_probe"], 3)
        self.assertEqual([tu["first_party_headers"] for tu in report["translation_units"]], [1, 4])
        self.assertEqual(report["translation_units"][0]["native_sdk_abi_probe_dependencies"], [])
        self.assertEqual(report["translation_units"][1]["native_sdk_api_probe_dependencies"], [api_rel])
        self.assertEqual(report["translation_units"][1]["native_sdk_abi_probe_dependencies"], [abi_rel])
        self.assertEqual(report["native_sdk_api_probe_sha256"], {api_rel: digest(api.read_bytes())})
        self.assertEqual(report["native_sdk_abi_probe_sha256"], {abi_rel: digest(abi.read_bytes())})
        self.assertEqual(report["native_sdk_abi_declaration_coverage"], "NOT ATTESTED")

    def test_existing_sdk_abi_probe_missing_from_entry(self):
        abi = self.root / "firmware/main/qualification_sdk_abi.inc"
        self.write(abi, b"// inert ABI probe", BASE_TIME)
        with self.assertRaisesRegex(Rejected, "SDK ABI probe dependency missing"):
            self.check()

    def test_sdk_abi_probe_not_allowed_for_core(self):
        abi = self.root / "firmware/main/qualification_sdk_abi.inc"
        self.write(abi, b"// inert ABI probe", BASE_TIME)
        self.closures[0].append(abi)
        self.closures[1].append(abi)
        self.write_deps()
        with self.assertRaisesRegex(Rejected, "unexpected first-party dependency"):
            self.check()

    def test_unknown_inc_is_not_a_native_probe(self):
        unknown = self.root / "firmware/main/unknown_native_probe.inc"
        self.write(unknown, b"// inert unknown probe", BASE_TIME)
        self.closures[1].append(unknown)
        self.write_deps()
        with self.assertRaisesRegex(Rejected, "unexpected first-party dependency"):
            self.check()

    def test_missing_entry_header(self):
        self.closures[1].remove(self.headers[0])
        self.write_deps()
        with self.assertRaisesRegex(Rejected, "inventory mismatch"):
            self.check()

    def test_missing_core_header(self):
        self.closures[0].remove(self.headers[1])
        self.write_deps()
        with self.assertRaisesRegex(Rejected, "core header dependency missing"):
            self.check()

    def test_forbidden_first_party_dependency(self):
        unexpected = self.root / "firmware/main/tests/helper.hpp"
        self.write(unexpected, b"// not in inventory", BASE_TIME)
        self.closures[1].append(unexpected)
        self.write_deps()
        with self.assertRaisesRegex(Rejected, "unexpected first-party dependency"):
            self.check()

    def test_duplicate_first_party_dependency(self):
        self.closures[1].append(self.headers[0])
        self.write_deps()
        with self.assertRaisesRegex(Rejected, "duplicate resolved first-party dependency"):
            self.check()

    def test_stale_timestamp_both_directions(self):
        for delta in (-1_000_000_000, 1_000_000_000):
            self.write_deps(timestamp_delta=delta)
            with self.subTest(delta=delta), self.assertRaisesRegex(Rejected, "record stale"):
                self.check()

    def test_newer_first_party_header(self):
        t = BASE_TIME + 20_000_000_000
        os.utime(self.headers[0], ns=(t, t))
        with self.assertRaisesRegex(Rejected, "dependency newer than object"):
            self.check()

    def test_ambiguous_record_output(self):
        self.write_deps(ambiguous=True)
        with self.assertRaisesRegex(Rejected, "missing/ambiguous"):
            self.check()

    def test_compile_database_hash_mismatch(self):
        self.db_path.write_bytes(self.db_path.read_bytes() + b" ")
        with self.assertRaisesRegex(Rejected, "database hash mismatch"):
            self.check()

    def test_compiler_and_source_hash_mismatch(self):
        self.compiler.write_bytes(b"changed inert compiler bytes")
        with self.assertRaisesRegex(Rejected, "compiler/source hash mismatch"):
            self.check()
        self.compiler.write_bytes(b"NOT AN EXECUTABLE")
        self.sources[0].write_bytes(b"// changed inert source")
        with self.assertRaisesRegex(Rejected, "compiler/source hash mismatch"):
            self.check()

    def test_response_hash_mismatch(self):
        self.response.write_bytes(b"-std=gnu++26 \n")
        with self.assertRaisesRegex(Rejected, "response file hash mismatch"):
            self.check()

    def test_wrong_commit_or_flash_receipt(self):
        with self.assertRaisesRegex(Rejected, "receipt identity"):
            audit(self.root, self.build, "c" * 40)
        self.receipt["flash_authorized"] = True
        self.write_receipt()
        with self.assertRaisesRegex(Rejected, "receipt identity"):
            self.check()

    def test_receipt_cannot_claim_product_qualification(self):
        self.receipt["product_qualification"] = "PASS"
        self.write_receipt()
        with self.assertRaisesRegex(Rejected, "receipt identity"):
            self.check()

    def test_wrong_compile_object(self):
        self.rows[0]["arguments"][-1] = self.rows[1]["output"]
        self.write_db()
        with self.assertRaisesRegex(Rejected, "object output path"):
            self.check()


if __name__ == "__main__":
    unittest.main()
