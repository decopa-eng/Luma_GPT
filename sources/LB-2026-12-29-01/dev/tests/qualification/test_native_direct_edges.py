"""Inert synthetic GCC -H/Ninja log fixtures; no compiler, firmware or device."""
import json
from pathlib import Path
import subprocess
import sys
import unittest

sys.dont_write_bytecode = True
import test_native_dependencies as base

GUARD = Path(__file__).resolve().parents[2] / "tools/architecture_guard/native_direct_edges.py"
sys.path.insert(0, str(GUARD.parent))
from native_direct_edges import audit, split_jobs, Rejected, SDK_COMMIT, SDK_TREE, FOOTER


class DirectFixtures(unittest.TestCase):
    def setUp(self):
        f = base.AuditFixtures(methodName="test_read_only_report_and_scope")
        self.addCleanup(f.doCleanups)
        f.setUp()
        self.f = f
        self.sdk = f.base / "sdk"
        self.toolchain = f.base / "toolchain"
        compiler = self.toolchain / "bin/xtensa-esp32-elf-g++"
        f.write(compiler, b"INERT COMPILER DRIVER", base.BASE_TIME)
        for row in f.rows:
            row["arguments"][0] = str(compiler)
            row["arguments"].insert(2, "-H")
        f.receipt["compile"]["compiler_sha256"] = {str(compiler): base.digest(compiler.read_bytes())}
        f.receipt["sdk_checkout"] = {"commit": SDK_COMMIT, "tree": SDK_TREE}
        f.write_db()
        self.api = f.root / "firmware/main/qualification_sdk_apis.inc"
        self.abi = f.root / "firmware/main/qualification_sdk_abi.inc"
        self.log = self.sdk / "components/log/include/esp_log.h"
        self.driver = self.sdk / "components/esp_driver_rmt/include/driver/rmt_tx.h"
        self.std = self.toolchain / "include/picolibc.h"
        self.config = f.build / "config/sdkconfig.h"
        for path in (self.api, self.abi, self.log, self.driver, self.std, self.config):
            f.write(path, b"// inert fixture file\n", base.BASE_TIME)
        f.closures[1] += [self.api, self.abi, self.log, self.driver, self.std, self.config]
        f.closures[0].append(self.std)
        f.write_deps()
        self.policy = f.root / "docs/architecture/dependency-policy.json"
        f.write(self.policy, json.dumps({"schema_version": 1, "targets": ["esp32"],
                                         "dependencies": {"app": ["contracts"], "contracts": []}}).encode(),
                base.BASE_TIME)
        self.stdout = f.build.parent / "native.stdout.log"
        self.stderr = f.build.parent / "native.stderr.log"
        self.core_block = [self.line(1, f.headers[1]), self.line(2, self.std)]
        self.entry_block = [self.line(1, f.headers[1]), self.line(1, f.headers[2]),
                            self.line(2, f.headers[0]), self.line(2, f.headers[3]),
                            self.line(1, self.api), self.line(2, self.driver), self.line(2, self.config),
                            self.line(1, self.abi), self.line(2, self.std),
                            self.line(1, self.log), self.line(2, f.vendor)]
        self.write_logs()

    @staticmethod
    def line(depth, path):
        return "." * depth + " " + path.as_posix()

    def output(self):
        prefix = self.f.output_dir
        lines = ["Qualification only; no flash or release. SDK " + SDK_COMMIT,
                 "Luma source " + base.COMMIT, "[516/528] Linking unrelated library",
                 "[517/528] Building CXX object " + prefix + "qualification_main.cpp.obj",
                 *self.entry_block,
                 "[518/528] Building CXX object " + prefix + "qualification_core.cpp.obj",
                 *self.core_block, "[519/528] Linking archive", FOOTER]
        return ("\n".join(lines) + "\n").encode()

    def write_logs(self, stderr=b""):
        self.stdout.write_bytes(self.output())
        self.stderr.write_bytes(stderr)

    def check(self):
        return audit(self.f.root, self.f.build, self.sdk, base.COMMIT, self.stdout, self.stderr)

    def reject(self, pattern):
        with self.assertRaisesRegex(Rejected, pattern):
            self.check()

    def test_complete_observed_edges_and_read_only(self):
        before = self.f.snapshot()
        report = self.check()
        self.assertEqual(self.f.snapshot(), before)
        self.assertEqual(report["first_party_flat_closure_match"], "PASS")
        self.assertEqual(report["direct_entered_header_edges"], "PASS")
        self.assertEqual(report["unentered_or_skipped_directives"], "NOT ATTESTED")
        self.assertEqual(report["link_isr_runtime_coverage"], "NOT ATTESTED")
        self.assertEqual(report["product_qualification"], "NOT RUN")
        self.assertFalse(report["flash_authorized"])
        core, entry = report["translation_units"]
        self.assertEqual(core["first_party_edge_observations"], 1)
        self.assertEqual(entry["first_party_edge_observations"], 6)
        self.assertEqual(entry["cross_module_edge_observations"], 1)
        self.assertEqual(report["sha256"]["native.stdout.log"], base.digest(self.stdout.read_bytes()))
        self.assertEqual(len(entry["first_party_to_external_edges"]), 4)
        self.assertEqual(len(entry["headers"]), 6)

    def test_optional_gcc_diagnostic_trailer(self):
        self.entry_block.extend(["Multiple include guards may be useful for:",
                                 str(self.std), str(self.config)])
        self.write_logs()
        self.assertEqual(self.check()["translation_units"][1]["diagnostic_line_count"], 3)

    def test_truncated_job_and_missing_flag(self):
        self.f.rows[0]["arguments"].remove("-H")
        self.f.write_db()
        self.reject("trace flag")
        self.f.rows[0]["arguments"].append("-H")
        self.f.write_db()
        raw = self.stdout.read_bytes().replace(b"[519/528]", b"[520/528]")
        self.stdout.write_bytes(raw)
        self.reject("ambiguous job boundary")

    def test_duplicate_flag_and_forced_include(self):
        row = self.f.rows[0]["arguments"]
        row.append("-H")
        self.f.write_db()
        self.reject("trace flag")
        row.pop()
        row.extend(["-include", str(self.std)])
        self.f.write_db()
        self.reject("forced/preprocessed include")

    def test_trace_outside_job_and_stderr(self):
        self.write_logs(self.line(1, self.std).encode())
        self.reject("outside buffered stdout job")
        self.write_logs()
        self.stdout.write_bytes(self.line(1, self.std).encode() + b"\n" + self.stdout.read_bytes())
        self.reject("outside target jobs")

    def test_duplicate_target_job(self):
        raw = self.stdout.read_bytes().replace(b"[519/528] Linking archive", b"[519/528] Building CXX object " +
                                                self.f.output_dir.encode() + b"qualification_main.cpp.obj")
        self.stdout.write_bytes(raw)
        self.reject("duplicate/unbounded object job")

    def test_missing_closure_and_impossible_depth(self):
        self.entry_block.remove(self.line(2, self.f.headers[3]))
        self.write_logs()
        self.reject("closure differs")
        self.entry_block[0] = self.line(3, self.f.headers[1])
        self.write_logs()
        self.reject("trace depth/path")

    def test_probe_inc_must_be_direct_entry_child(self):
        i = self.entry_block.index(self.line(1, self.abi))
        self.entry_block[i:i+2] = [self.line(2, self.abi), self.line(3, self.std)]
        self.write_logs()
        self.reject("declaration/ABI probe owner")

    def test_forbidden_private_cross_module_edge(self):
        i = self.entry_block.index(self.line(2, self.f.headers[3]))
        self.entry_block[i] = self.line(3, self.f.headers[3])
        self.write_logs()
        self.reject("forbidden/private edge")

    def test_portable_header_cannot_include_sdk_directly(self):
        self.core_block.append(self.line(2, self.driver))
        self.write_logs()
        self.reject("unauthorized direct SDK")

    def test_first_party_entered_by_vendor_rejected(self):
        self.entry_block.remove(self.line(2, self.f.headers[3]))
        self.entry_block.append(self.line(3, self.f.headers[3]))
        self.write_logs()
        self.reject("unexpected first-party header/parent")

    def test_probe_and_trace_must_match_audited_flat_receipt(self):
        self.f.closures[1].remove(self.abi)
        self.f.write_deps()
        self.reject("SDK ABI probe dependency missing")

    def test_unexpected_extra_first_party_include(self):
        p = self.f.root / "firmware/main/unknown.inc"
        self.f.write(p, b"// inert", base.BASE_TIME)
        self.entry_block.append(self.line(1, p))
        self.write_logs()
        self.reject("unexpected first-party header/parent")

    def test_missing_checkout_footer_and_malformed_trace(self):
        raw = self.stdout.read_bytes()
        with self.assertRaisesRegex(Rejected, "checkout/footer markers"):
            split_jobs(raw.replace(FOOTER.encode(), b"NOT A FOOTER"), b"", base.COMMIT)
        self.entry_block.append("! PCH invalid")
        self.write_logs()
        self.reject("malformed tree row")

    def test_canonical_log_path_only_and_cli(self):
        moved = self.f.base / "other.stdout.log"
        moved.write_bytes(self.stdout.read_bytes())
        with self.assertRaisesRegex(Rejected, "canonical fresh batch log"):
            audit(self.f.root, self.f.build, self.sdk, base.COMMIT, moved, self.stderr)
        before = self.f.snapshot()
        result = subprocess.run([sys.executable, "-B", str(GUARD), "--root", str(self.f.root),
                                 "--build", str(self.f.build), "--sdk", str(self.sdk),
                                 "--native-log", str(self.stdout), "--native-stderr", str(self.stderr),
                                 "--source-commit", base.COMMIT], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["direct_entered_header_edges"], "PASS")
        self.assertEqual(self.f.snapshot(), before)


if __name__ == "__main__":
    unittest.main()
