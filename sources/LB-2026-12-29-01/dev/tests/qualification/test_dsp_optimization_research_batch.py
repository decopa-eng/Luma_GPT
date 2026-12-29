"""Inert EV135 batch fixtures: synthetic receipts only, no compiler, SDK or hardware."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_dsp_optimization_research_batch as batch
from run_optimization_comparison import ARGV_CONTROL, FIRST_PARTY

SOURCE = {"commit": "a" * 40, "tree": "b" * 40, "submodule_status": ""}
SDK = {"commit": batch.CANDIDATE, "tree": batch.SDK_TREE, "submodule_status": ""}
DSP = {"commit": "c" * 40, "tree": "d" * 40}
HEADERS = {"fixture.h": {"git_blob": "e" * 40, "sha256": "f" * 64}}
FIRST = {"fixture.cpp": {"git_blob": "0" * 40, "sha256": "1" * 64}}
CONTROLS = (ARGV_CONTROL,
            "same_non_optimization_config_values", "same_generated_specs",
            "same_link_response_path_view", "same_structural_inputs", "same_source_date_epoch", "same_direct_archive_inventory")


class ResearchBatch(unittest.TestCase):
    def fake(self, root, *, dsp=True, opt=True, fail=(), omit=(), interrupt=None,
             mutations=None, preflight=None, bad_returncode=None, bad_flag=False, missing_log=False,
             bad_projection=None):
        invoked = {}
        base = {"schema": 1, "status": "PASS", "flash_authorized": False, "source_checkout": SOURCE}
        spectral = dict(base, kind="esp-dsp-host-ansi-spectral-research", dsp_checkout=DSP,
                        vendor_headers=HEADERS, first_party_inputs=FIRST, checkout_unchanged=True,
                        actual_backend_execution="HOST_ANSI_ONLY", sanitizers=["address", "undefined"],
                        physical="NOT_RUN", ae32_execution="NOT_RUN", product_composition="NOT_RUN",
                        hardware_performance="NOT_RUN", sdk_config_native_abi="NOT_RUN", license_release_approval="NOT_RUN",
                        leak_detection_enabled=True, network_used=False,
                        harness_result={"fixture": True})
        optimization = dict(base, kind="canonical-esp32-optimization-variant-observation", sdk_checkout=SDK,
                            checkouts_unchanged=True, physical="NOT RUN", hil="NOT RUN",
                            product_qualification="NOT RUN", LTO="NOT RUN", target_timing="NOT RUN",
                            runtime_behavior="NOT RUN", full_toolchain_package_lock="NOT RUN",
                            comparison={"status": "PASS", **dict.fromkeys(CONTROLS, True)})

        def validate(harness):
            if harness != {"fixture": True}:
                raise ValueError("synthetic invalid harness")

        def runner(name, command, scratch, env, limit):
            self.assertGreater(limit, 0)
            self.assertEqual(env["IDF_COMPONENT_MANAGER"], "0")
            invoked[name] = command
            (scratch / (name + ".stdout.log")).write_bytes(b"fixture bounded log\n")
            (scratch / (name + ".stderr.log")).write_bytes(b"failure text\n" if name in fail else b"")
            status = "INTERRUPTED" if name == interrupt else "FAIL" if name in fail else "PASS"
            if name in batch.RECEIPTS and name not in omit and status == "PASS":
                report = spectral if name == "dsp_spectral" else optimization
                if name == "optimization":
                    builds = {}
                    for label in ("size", "performance"):
                        prefix = batch.OPT_DIR + "/" + label + "/"
                        digests = {}
                        for relative in ("native.stdout.log", "native.stderr.log", "esp32/qualification_audit.json"):
                            file = scratch / (prefix + relative)
                            file.parent.mkdir(parents=True, exist_ok=True)
                            file.write_bytes(b"synthetic build evidence")
                            digests[relative] = batch.digest(file)
                            if missing_log and label == "performance" and relative == "native.stderr.log":
                                file.unlink()
                        marker_tokens = 0 if label == "size" else 1
                        views = {row: {"sha256": "a" * 64, "arguments": 7, "optimization_tokens": 1,
                                       "raw_arguments": 7 + marker_tokens,
                                       "performance_profile_marker_tokens": marker_tokens} for row in FIRST_PARTY}
                        if bad_projection is not None and bad_projection[0] == label:
                            _, field, value = bad_projection
                            views[FIRST_PARTY[0]][field] = value
                        builds[label] = {"status": "PASS", "returncode": 0, "evidence": {
                            "receipt": digests.pop("esp32/qualification_audit.json"), "logs": digests,
                            "optimization_profile": label,
                            "effective_optimization": "-Os" if label == "size" or bad_flag else "-O2",
                            "first_party_expanded_argv": views}}
                    report["builds"] = builds
                report.update((mutations or {}).get(name, {}))
                path = scratch / batch.RECEIPTS[name]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(json.dumps(report).encode())
                (path.parent / "unrelated.elf").write_bytes(b"not archive evidence")
            return {"name": name, "status": status, "returncode": 1 if status != "PASS" or
                    name == bad_returncode else 0}

        with patch.object(batch, "validate_spectral_result", side_effect=validate):
            steps = batch.execute_steps(root, SOURCE, root / "esp-dsp" if dsp else None,
                DSP if dsp else None, HEADERS if dsp else None, FIRST if dsp else None, SDK if opt else None,
                root, {"IDF_COMPONENT_MANAGER": "0"}, dsp, opt, preflight, runner)
        return steps, invoked

    def test_spectral_only(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked = self.fake(root, opt=False)
            self.assertEqual(tuple(invoked), batch.REQUIRED + batch.DSP)
            command = invoked["dsp_spectral"]
            self.assertEqual(command[command.index("--source-commit") + 1], SOURCE["commit"])
            self.assertEqual(command[command.index("--esp-dsp") + 1], str(root / "esp-dsp"))
            self.assertEqual(command[command.index("--output") + 1], str(root / batch.DSP_RECEIPT))
            self.assertTrue(batch.batch_passed(steps, True, True, False))
            self.assertFalse(batch.batch_passed(steps, False, True, False))
            self.assertTrue(all(steps[n]["status"] == "NOT RUN" for n in (*batch.EXCLUDED, *batch.OPT)))

    def test_optimization_only(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked = self.fake(root, dsp=False)
            self.assertEqual(tuple(invoked), batch.REQUIRED + batch.OPT)
            command = invoked["optimization"]
            self.assertEqual(command[command.index("--source-commit") + 1], SOURCE["commit"])
            self.assertEqual(command[command.index("--output") + 1], str(root / batch.OPT_DIR))
            self.assertTrue(batch.batch_passed(steps, True, False, True))

    def test_neither_selection_not_acceptable(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, _ = self.fake(Path(folder).resolve(), dsp=False, opt=False)
            self.assertFalse(batch.batch_passed(steps, True, False, False))

    def test_independent_fixture_failure(self):
        for failed, skipped in (("fixture_spectral", "dsp_spectral"),
                                 ("fixture_optimization", "optimization"),
                                 ("fixture_profile_build", "optimization"),
                                 ("fixture_build_boundary", "optimization")):
            with self.subTest(failed=failed), tempfile.TemporaryDirectory() as folder:
                steps, invoked = self.fake(Path(folder).resolve(), fail=(failed,))
                self.assertNotIn(skipped, invoked)
                other = "optimization" if skipped == "dsp_spectral" else "dsp_spectral"
                self.assertEqual(steps[other]["status"], "PASS")
                self.assertFalse(batch.batch_passed(steps, True, True, True))

    def test_failed_shared_fixture_gates_both(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), fail=("fixture_research_batch",))
            self.assertTrue(set(batch.RECEIPTS).isdisjoint(invoked))
            self.assertFalse(batch.batch_passed(steps, True, True, True))

    def test_independent_child_failure_and_logs(self):
        for failed, other in (("dsp_spectral", "optimization"), ("optimization", "dsp_spectral")):
            with self.subTest(failed=failed), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, _ = self.fake(root, fail=(failed,))
                self.assertEqual(steps[other]["status"], "PASS")
                self.assertFalse(batch.batch_passed(steps, True, True, True))
                batch.write_evidence(root, root / "result.zip", {"status": "FAIL", "steps": steps})
                with zipfile.ZipFile(root / "result.zip") as z:
                    self.assertEqual(z.read(failed + ".stderr.log"), b"failure text\n")
                    self.assertIn(batch.RECEIPTS[other], z.namelist())

    def test_independent_preflight_failure(self):
        for name, other in (("dsp_spectral", "optimization"), ("optimization", "dsp_spectral")):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, invoked = self.fake(root, preflight={name: "identity unavailable"})
                self.assertNotIn(name, invoked)
                self.assertEqual(steps[name]["status"], "FAIL")
                self.assertFalse(steps[name]["executed"])
                self.assertEqual(steps[other]["status"], "PASS")
                self.assertFalse(batch.batch_passed(steps, True, True, True))
                self.assertEqual((root / (name + ".stderr.log")).read_text(), "identity unavailable\n")

    def test_pass_requires_real_child_status_and_receipt(self):
        for name in batch.RECEIPTS:
            for flags in ({"omit": (name,)}, {"bad_returncode": name}):
                with self.subTest(name=name, flags=flags), tempfile.TemporaryDirectory() as folder:
                    steps, _ = self.fake(Path(folder).resolve(), **flags)
                    self.assertEqual(steps[name]["status"], "FAIL")

    def test_spectral_receipt_boundaries(self):
        for change in ({"source_checkout": {}}, {"dsp_checkout": {}}, {"vendor_headers": {}}, {"first_party_inputs": {}},
                       {"checkout_unchanged": False}, {"physical": "PASS"},
                       {"ae32_execution": "PASS"}, {"flash_authorized": True},
                       {"actual_backend_execution": "NATIVE"}, {"harness_result": {}},
                       {"sanitizers": ["undefined"]}, {"leak_detection_enabled": False}, {"network_used": True},
                       {"hardware_performance": "PASS"}, {"sdk_config_native_abi": "PASS"},
                       {"license_release_approval": "PASS"}):
            with self.subTest(change=change), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), opt=False, mutations={"dsp_spectral": change})
                self.assertEqual(steps["dsp_spectral"]["status"], "FAIL")

    def test_optimization_receipt_boundaries(self):
        for change in ({"source_checkout": {}}, {"sdk_checkout": {}}, {"checkouts_unchanged": False},
                       {"physical": "PASS"}, {"hil": "PASS"}, {"product_qualification": "PASS"},
                       {"LTO": "PASS"}, {"target_timing": "PASS"}, {"runtime_behavior": "PASS"},
                       {"full_toolchain_package_lock": "PASS"}, {"flash_authorized": True}, {"comparison": {}}, {"builds": {}},
                       *({"comparison": {"status": "PASS", **dict.fromkeys(CONTROLS, True), key: False}}
                         for key in CONTROLS)):
            with self.subTest(change=change), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), dsp=False, mutations={"optimization": change})
                self.assertEqual(steps["optimization"]["status"], "FAIL")
        for flags in ({"bad_flag": True}, {"missing_log": True}):
            with self.subTest(flags=flags), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), dsp=False, **flags)
                self.assertEqual(steps["optimization"]["status"], "FAIL")

    def test_optimization_projected_marker_receipts_rejected(self):
        for change in (("size", "performance_profile_marker_tokens", 1),
                       ("performance", "performance_profile_marker_tokens", 0),
                       ("performance", "performance_profile_marker_tokens", True),
                       ("performance", "raw_arguments", 7),
                       ("performance", "sha256", "b" * 64)):
            with self.subTest(change=change), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), dsp=False, bad_projection=change)
                self.assertEqual(steps["optimization"]["status"], "FAIL")
                self.assertIn("argv/profile marker evidence", steps["optimization"]["reason"])

    def test_interrupt_stops_later_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), interrupt="dsp_spectral")
            self.assertEqual(tuple(invoked), batch.REQUIRED + batch.DSP)
            self.assertEqual(steps["optimization"]["reason"], "batch interrupted")

    def test_archive_complete_and_exclusive(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _ = self.fake(root)
            summary = {"status": "PASS", "steps": steps}
            self.assertTrue(batch.batch_passed(steps, True, True, True))
            out = root / "result.zip"
            batch.write_evidence(root, out, summary)
            self.assertEqual(summary["status"], "PASS")
            with zipfile.ZipFile(out) as archive:
                expected = set(batch.RECEIPTS.values()) | set(batch.OPT_EVIDENCE) | {
                    n + s for n in batch.LOG_STEPS for s in (".stdout.log", ".stderr.log")} | {
                    "summary.json", "sha256-manifest.json"}
                self.assertEqual(set(archive.namelist()), expected)
                self.assertIsNone(archive.testzip())
                manifest = json.loads(archive.read("sha256-manifest.json"))["files"]
                self.assertEqual(set(manifest), expected - {"sha256-manifest.json"})
                for name, meta in manifest.items():
                    raw = archive.read(name)
                    self.assertEqual(meta, {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()})
            with self.assertRaises(ValueError):
                batch.write_evidence(root, out, summary)

    def test_archive_missing_replaced_aliased_evidence(self):
        for variant in ("missing", "replaced", "directory", "related_changed"):
            with self.subTest(variant=variant), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, _ = self.fake(root)
                path = root / batch.DSP_RECEIPT
                if variant == "missing":
                    path.unlink()
                elif variant == "replaced":
                    path.write_bytes(b"{}")
                elif variant == "directory":
                    path.unlink()
                    path.mkdir()
                else:
                    (root / batch.OPT_EVIDENCE[0]).write_bytes(b"different")
                summary = {"status": "PASS", "steps": steps}
                batch.write_evidence(root, root / "result.zip", summary)
                self.assertEqual(summary["status"], "FAIL")

    def test_path_boundaries_and_missing_optional_preflight(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            src, dsp, sdk = (root / n for n in ("src", "esp-dsp", "sdk"))
            src.mkdir()
            dsp.mkdir()
            out = root / "result.zip"
            self.assertEqual(batch.safe_paths(src, dsp, sdk, out), out)
            self.assertEqual(batch.safe_paths(src, None, sdk, out), out)
            for d, s, o in ((src, sdk, out), (dsp, dsp, out), (dsp, src / "sdk", out),
                            (dsp, sdk, src / "bad.zip"), (dsp, sdk, dsp / "bad.zip"),
                            (dsp, sdk, Path("relative.zip"))):
                with self.subTest(d=d, s=s, o=o), self.assertRaises((ValueError, OSError)):
                    batch.safe_paths(src, d, s, o)


if __name__ == "__main__":
    unittest.main()
