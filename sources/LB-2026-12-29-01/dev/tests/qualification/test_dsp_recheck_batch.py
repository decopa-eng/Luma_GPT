"""Inert owner batch fixtures: no compiler, real SDK, network, or hardware."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_dsp_recheck_batch as batch
from qualify_esp_dsp_host import NAMES

SOURCE = {"commit": "a" * 40, "tree": "b" * 40, "submodule_status": ""}
SDK = {"commit": batch.CANDIDATE, "tree": batch.SDK_TREE, "submodule_status": ""}
DSP = {"commit": "c" * 40, "tree": "d" * 40, "submodule_status": "", "selected_inputs": {"a": "b"}}
HEADERS = {"header": {"sha256": "1" * 64}}
FIRST = {"file": {"sha256": "2" * 64}}


def harness():
    return {"schema": 1, "status": "PASS", "n": 512, "max_input_component": 8192,
            "tolerance_lsb": 24, "vectors": [{"name": n, "max_error_lsb": 0.5,
                "repeat_equal": True, "output_fnv1a64": "a" * 16} for n in NAMES],
            "caller_owned": {"memalign_calls": 0, "free_calls": 0, "repeat_init_retains_table": True,
                             "deinit_retains_pointer_and_size": True},
            "vendor_owned": {"memalign_calls": 1, "free_calls": 1, "allocated_bytes": 1024, "alignment": 16},
            "invalid_length_and_uninitialized": True, "canaries": True, "independent_bit_reversal": True}


class DspRecheckBatch(unittest.TestCase):
    def fake(self, root, *, repro=False, fail=(), omit=(), interrupt=None, mutations=None):
        invoked = {}
        base = {"schema": 1, "status": "PASS", "source_checkout": SOURCE, "flash_authorized": False}
        dsp = dict(base, kind="esp-dsp-host-ansi-numeric-research", dsp_checkout=DSP,
                   vendor_headers=HEADERS, first_party_inputs=FIRST, actual_backend_execution="HOST_ANSI_ONLY",
                   network_used=False, sanitizers=["address", "undefined"], harness_result=harness(),
                   **dict.fromkeys(("physical", "hardware_performance", "ae32_execution", "product_composition",
                                    "license_release_approval", "sdk_config_native_abi"), "NOT_RUN"))
        reproduction = dict(base, kind="canonical-esp32-reproducibility-observation", sdk_checkout=SDK,
                            checkouts_unchanged=True, comparison={"byte_reproducibility": "SELECTED_BYTES_DIFFER",
                            "state": "OBSERVED", "same_inputs_observed": True, "full_reproducibility": "NOT ATTESTED"},
                            physical="NOT RUN", product_qualification="NOT RUN", optimization_variants="NOT RUN")

        def runner(name, command, scratch, env, limit):
            self.assertGreater(limit, 0)
            self.assertEqual(env["IDF_COMPONENT_MANAGER"], "0")
            invoked[name] = command
            (scratch / (name + ".stdout.log")).write_bytes(b"fixture bounded log\n")
            (scratch / (name + ".stderr.log")).write_bytes(b"failure text\n" if name in fail else b"")
            status = "INTERRUPTED" if name == interrupt else "FAIL" if name in fail else "PASS"
            if name in batch.RECEIPTS and name not in omit and status == "PASS":
                report = dsp if name == "dsp_host_ansi" else reproduction
                if name == "native_reproducibility":
                    builds = {}
                    for label in ("repeat-a", "repeat-b"):
                        prefix = batch.REPRO_DIR + "/" + label + "/"
                        digests = {}
                        for relative in ("native.stdout.log", "native.stderr.log", "esp32/qualification_audit.json"):
                            file = scratch / (prefix + relative)
                            file.parent.mkdir(parents=True, exist_ok=True)
                            file.write_bytes(b"synthetic build evidence")
                            digests[relative] = batch.digest(file)
                        builds[label] = {"status": "PASS", "returncode": 0, "evidence": {
                            "receipt": digests.pop("esp32/qualification_audit.json"), "logs": digests}}
                    report["builds"] = builds
                report.update((mutations or {}).get(name, {}))
                path = scratch / batch.RECEIPTS[name]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(json.dumps(report).encode())
                (path.parent / "unrelated.elf").write_bytes(b"not archive evidence")
            return {"name": name, "status": status, "returncode": 0 if status == "PASS" else 1}

        steps = batch.execute_steps(root, SOURCE, root / "esp-dsp", DSP, HEADERS, FIRST,
                                    SDK if repro else None, root, {"IDF_COMPONENT_MANAGER": "0"}, runner)
        return steps, invoked

    def test_only_dsp_required_without_sdk(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked = self.fake(root)
            self.assertEqual(tuple(invoked), batch.REQUIRED)
            self.assertEqual(invoked["dsp_host_ansi"][invoked["dsp_host_ansi"].index("--source-commit") + 1], SOURCE["commit"])
            self.assertEqual(invoked["dsp_host_ansi"][-1], str(root / batch.DSP_RECEIPT))
            self.assertTrue(batch.batch_passed(steps, True, False))
            self.assertFalse(batch.batch_passed(steps, False, False))
            self.assertFalse(batch.batch_passed(steps, True, True))
            self.assertTrue(all(steps[n]["status"] == "NOT RUN" for n in (*batch.EXCLUDED, *batch.OPTIONAL)))

    def test_optional_build_observation_not_byte_equality(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked = self.fake(root, repro=True)
            self.assertEqual(tuple(invoked), batch.REQUIRED + batch.OPTIONAL)
            self.assertEqual(invoked["native_reproducibility"][-1], str(root / batch.REPRO_DIR))
            self.assertEqual(steps["native_reproducibility"]["byte_reproducibility"], "SELECTED_BYTES_DIFFER")
            self.assertTrue(batch.batch_passed(steps, True, True))

    def test_fixture_failure_gates_corresponding_child(self):
        for failed, skipped in (("fixture_dsp_host", "dsp_host_ansi"), ("fixture_reproducibility", "native_reproducibility")):
            with self.subTest(failed=failed), tempfile.TemporaryDirectory() as folder:
                steps, invoked = self.fake(Path(folder).resolve(), repro=True, fail=(failed,))
                self.assertNotIn(skipped, invoked)
                self.assertFalse(batch.batch_passed(steps, True, True))
                other = "native_reproducibility" if skipped == "dsp_host_ansi" else "dsp_host_ansi"
                self.assertEqual(steps[other]["status"], "PASS")

    def test_failed_batch_fixture_gates_both_actual_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), repro=True, fail=("fixture_dsp_recheck",))
            self.assertNotIn("dsp_host_ansi", invoked)
            self.assertNotIn("native_reproducibility", invoked)
            self.assertFalse(batch.batch_passed(steps, True, True))

    def test_failure_keeps_repro_observation_and_failed_logs(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _ = self.fake(root, repro=True, fail=("dsp_host_ansi",))
            self.assertEqual(steps["native_reproducibility"]["status"], "PASS")
            self.assertFalse(batch.batch_passed(steps, True, True))
            batch.write_evidence(root, root / "result.zip", {"status": "FAIL", "steps": steps})
            with zipfile.ZipFile(root / "result.zip") as z:
                self.assertEqual(z.read("dsp_host_ansi.stderr.log"), b"failure text\n")
                self.assertNotIn(batch.DSP_RECEIPT, z.namelist())

    def test_success_requires_receipt(self):
        for name in batch.RECEIPTS:
            with self.subTest(name=name), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), repro=True, omit=(name,))
                self.assertEqual(steps[name]["status"], "FAIL")

    def test_dsp_receipt_identity_and_scope(self):
        for patch in ({"dsp_checkout": {}}, {"first_party_inputs": {}}, {"vendor_headers": {}},
                      {"source_checkout": {}}, {"schema": True}, {"flash_authorized": True},
                      {"network_used": True}, {"ae32_execution": "PASS"}, {"sanitizers": []},
                      {"harness_result": {}}, {"harness_result": dict(harness(), tolerance_lsb=25)}):
            with self.subTest(patch=patch), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), mutations={"dsp_host_ansi": patch})
                self.assertEqual(steps["dsp_host_ansi"]["status"], "FAIL")

    def test_repro_receipt_scope(self):
        for patch in ({"sdk_checkout": {}}, {"checkouts_unchanged": False}, {"physical": "PASS"},
                      {"optimization_variants": "PASS"}, {"comparison": {}}, {"builds": {}}):
            with self.subTest(patch=patch), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), repro=True, mutations={"native_reproducibility": patch})
                self.assertEqual(steps["native_reproducibility"]["status"], "FAIL")

    def test_interruption_skips_all_later_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), repro=True, interrupt="fixture_dsp_recheck")
            self.assertEqual(tuple(invoked), batch.REQUIRED[:2])
            self.assertEqual(steps["native_reproducibility"]["reason"], "batch interrupted")

    def test_archive_manifest_and_no_overwrite(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _ = self.fake(root, repro=True)
            summary = {"status": "PASS", "steps": steps}
            out = root / "result.zip"
            batch.write_evidence(root, out, summary)
            self.assertEqual(summary["status"], "PASS")
            with zipfile.ZipFile(out) as z:
                expected = set(batch.RECEIPTS.values()) | set(batch.REPRO_EVIDENCE) | {n + s for n in batch.LOG_STEPS for s in (".stdout.log", ".stderr.log")} | {"summary.json", "sha256-manifest.json"}
                self.assertEqual(set(z.namelist()), expected)
                self.assertIsNone(z.testzip())
                manifest = json.loads(z.read("sha256-manifest.json"))["files"]
                self.assertEqual(set(manifest), expected - {"sha256-manifest.json"})
                for name, metadata in manifest.items():
                    raw = z.read(name)
                    self.assertEqual(metadata, {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()})
            with self.assertRaises(ValueError):
                batch.write_evidence(root, out, summary)

    def test_archive_missing_replaced_or_aliased_evidence(self):
        for variant in ("missing", "replaced", "directory", "related_changed"):
            with self.subTest(variant=variant), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, _ = self.fake(root, repro=True)
                path = root / batch.DSP_RECEIPT
                if variant == "missing":
                    path.unlink()
                elif variant == "replaced":
                    path.write_bytes(b"{}")
                elif variant == "directory":
                    path.unlink()
                    path.mkdir()
                else:
                    (root / batch.REPRO_EVIDENCE[0]).write_bytes(b"different")
                summary = {"status": "PASS", "steps": steps}
                batch.write_evidence(root, root / "result.zip", summary)
                self.assertEqual(summary["status"], "FAIL")

    def test_safe_paths_no_sdk_dependency_and_boundaries(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            src, dsp, sdk = (root / p for p in ("src", "esp-dsp", "sdk"))
            for p in (src, dsp, sdk):
                p.mkdir()
            output = root / "result.zip"
            self.assertEqual(batch.safe_paths(src, dsp, None, output), output)
            self.assertEqual(batch.safe_paths(src, dsp, sdk, output), output)
            for D, S, O in ((dsp, src, output), (dsp, None, dsp / "bad.zip"),
                            (dsp, sdk, sdk / "bad.zip"), (dsp, None, src / "bad.zip"),
                            (dsp, None, Path("relative.zip"))):
                with self.subTest(D=D, S=S, O=O), self.assertRaises(ValueError):
                    batch.safe_paths(src, D, S, O)


if __name__ == "__main__":
    unittest.main()
