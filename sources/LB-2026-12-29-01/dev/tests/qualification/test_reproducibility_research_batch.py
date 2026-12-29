"""Inert EV134 batch fixtures: no compiler, SDK, network, or board access."""
import base64
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_reproducibility_research_batch as batch

SOURCE = {"commit": "a" * 40, "tree": "b" * 40, "submodule_status": ""}
SDK = {"commit": batch.CANDIDATE, "tree": batch.SDK_TREE, "submodule_status": ""}
CONFIG = {"CONFIG_APP_REPRODUCIBLE_BUILD": "y", "CONFIG_COMPILER_HIDE_PATHS_MACROS": "y",
          "CONFIG_APP_COMPILE_TIME_DATE": "n", "CONFIG_BOOTLOADER_COMPILE_TIME_DATE": "n"}
PROFILE = "C/Picolibc/-Os/IDF-reproducible"


def embedded(raw):
    return {"raw": batch.bytes_digest(raw), "raw_base64": base64.b64encode(raw).decode("ascii"),
            "path_view_sha256": hashlib.sha256(raw).hexdigest(), "replacements": 0}


class ReproducibilityResearchBatch(unittest.TestCase):
    def fake(self, root, *, prior=True, profile=True, fail=(), omit=(), interrupt=None, mutations=None,
             bad_input=False, bad_specs=False):
        invoked = {}
        base = {"schema": 1, "status": "PASS", "flash_authorized": False,
                "physical": "NOT RUN", "product_qualification": "NOT RUN"}
        history = dict(base, kind="ev133-retained-reproducibility-diagnosis-only", analyzer_checkout=SOURCE,
                       historical_report={"sha256": batch.PRIOR_REPORT_SHA256}, historical_sdk_checkout=SDK,
                       historical_source_checkout={"commit": batch.PRIOR_COMMIT, "tree": batch.PRIOR_TREE},
                       historical_comparison_status="FAIL", historical_raw_output_differences_preserved=True,
                       new_native_build="NOT RUN", firmware_execution="NOT RUN", full_reproducibility="NOT ATTESTED")
        reproduction = dict(base, kind="canonical-esp32-reproducibility-observation", source_checkout=SOURCE,
                            sdk_checkout=SDK, checkouts_unchanged=True, profile=PROFILE, optimization_variants="NOT RUN",
                            comparison={"byte_reproducibility": "SELECTED_BYTES_DIFFER", "state": "OBSERVED",
                                        "same_path_normalized_inputs_observed": True, "full_reproducibility": "NOT ATTESTED",
                                        "reproducible_profile_non_path_inputs_equal": True,
                                        "generated_specs_raw_equal": True, "response_literal_root_path_views_equal": {
                                            "toolchain/cxxflags": True, "toolchain/ldflags": True}})

        def runner(name, command, scratch, env, limit):
            self.assertGreater(limit, 0)
            self.assertEqual(env["IDF_COMPONENT_MANAGER"], "0")
            invoked[name] = command
            (scratch / (name + ".stdout.log")).write_bytes(b"fixture bounded log\n")
            (scratch / (name + ".stderr.log")).write_bytes(b"failure text\n" if name in fail else b"")
            status = "INTERRUPTED" if name == interrupt else "FAIL" if name in fail else "PASS"
            if name in batch.RECEIPTS and name not in omit and status == "PASS":
                report = history if name == "prior_diagnostic" else reproduction
                if name == "reproducible_profile":
                    builds = {}
                    for label in ("repeat-a", "repeat-b"):
                        prefix = batch.REPRO_DIR + "/" + label + "/"
                        digests = {}
                        for relative in ("native.stdout.log", "native.stderr.log", "esp32/qualification_audit.json"):
                            file = scratch / (prefix + relative)
                            file.parent.mkdir(parents=True, exist_ok=True)
                            file.write_bytes(b"synthetic build evidence")
                            digests[relative] = batch.digest(file)
                        inputs = {"toolchain/cxxflags": embedded(b"-Os"), "toolchain/ldflags": embedded(b"-lfoo"),
                                  "specs/picolibc.specs": embedded(b"same specs" if not bad_specs or label == "repeat-a" else b"different")}
                        artifacts = {n: d["raw"].copy() for n, d in inputs.items() if n.startswith("toolchain/")}
                        if bad_input:
                            inputs["toolchain/cxxflags"]["raw_base64"] = "AAAA"
                        builds[label] = {"status": "PASS", "returncode": 0, "evidence": {
                            "receipt": digests.pop("esp32/qualification_audit.json"), "logs": digests,
                            "reproducible_profile": {"profile": PROFILE, "resolved_config": CONFIG,
                                                     "byte_reproducibility": "NOT ATTESTED BY PROFILE CHECK"},
                            "reproducible_inputs": inputs, "artifacts": artifacts}}
                    report["builds"] = builds
                report.update((mutations or {}).get(name, {}))
                path = scratch / batch.RECEIPTS[name]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(json.dumps(report).encode())
                (path.parent / "unrelated.elf").write_bytes(b"not archive evidence")
            return {"name": name, "status": status, "returncode": 0 if status == "PASS" else 1}

        steps = batch.execute_steps(root, SOURCE, SDK if profile else None, root / "previous" if prior else None,
                                    root, {"IDF_COMPONENT_MANAGER": "0"}, runner)
        return steps, invoked

    def test_prior_without_sdk(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked = self.fake(root, profile=False)
            self.assertEqual(tuple(invoked), batch.REQUIRED + batch.PRIOR)
            command = invoked["prior_diagnostic"]
            self.assertEqual(command[command.index("--source-commit") + 1], SOURCE["commit"])
            self.assertEqual(command[command.index("--previous-output") + 1], str(root / "previous"))
            self.assertTrue(batch.batch_passed(steps, True, True, False))
            self.assertFalse(batch.batch_passed(steps, False, True, False))
            self.assertTrue(all(steps[n]["status"] == "NOT RUN" for n in (*batch.EXCLUDED, *batch.PROFILE)))

    def test_profile_only_and_different_bytes_are_observation(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked = self.fake(root, prior=False)
            self.assertEqual(tuple(invoked), batch.REQUIRED + batch.PROFILE)
            self.assertIn("--reproducible", invoked["reproducible_profile"])
            self.assertEqual(steps["reproducible_profile"]["byte_reproducibility"], "SELECTED_BYTES_DIFFER")
            self.assertTrue(batch.batch_passed(steps, True, False, True))
            self.assertTrue(all(steps[n]["status"] == "NOT RUN" for n in batch.PRIOR))

    def test_fixture_failure_gates_corresponding_child(self):
        for failed, skipped in (("fixture_prior_diagnostic", "prior_diagnostic"),
                                ("fixture_profile_comparison", "reproducible_profile"),
                                ("fixture_profile_build", "reproducible_profile"),
                                ("fixture_build_boundary", "reproducible_profile")):
            with self.subTest(failed=failed), tempfile.TemporaryDirectory() as folder:
                steps, invoked = self.fake(Path(folder).resolve(), fail=(failed,))
                self.assertNotIn(skipped, invoked)
                self.assertFalse(batch.batch_passed(steps, True, True, True))
                other = "reproducible_profile" if skipped == "prior_diagnostic" else "prior_diagnostic"
                self.assertEqual(steps[other]["status"], "PASS")

    def test_failed_shared_fixture_gates_both(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), fail=("fixture_research_batch",))
            self.assertTrue(set(batch.RECEIPTS).isdisjoint(invoked))
            self.assertFalse(batch.batch_passed(steps, True, True, True))

    def test_child_failure_independent_and_logs_preserved(self):
        for failed, other in (("prior_diagnostic", "reproducible_profile"), ("reproducible_profile", "prior_diagnostic")):
            with self.subTest(failed=failed), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, _ = self.fake(root, fail=(failed,))
                self.assertEqual(steps[other]["status"], "PASS")
                self.assertFalse(batch.batch_passed(steps, True, True, True))
                batch.write_evidence(root, root / "result.zip", {"status": "FAIL", "steps": steps})
                with zipfile.ZipFile(root / "result.zip") as z:
                    self.assertEqual(z.read(failed + ".stderr.log"), b"failure text\n")
                    self.assertIn(batch.RECEIPTS[other], z.namelist())

    def test_success_requires_receipt(self):
        for name in batch.RECEIPTS:
            with self.subTest(name=name), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), omit=(name,))
                self.assertEqual(steps[name]["status"], "FAIL")

    def test_prior_receipt_identity_and_scope(self):
        for patch in ({"analyzer_checkout": {}}, {"historical_source_checkout": {}}, {"historical_sdk_checkout": {}},
                      {"historical_report": {"sha256": "0" * 64}}, {"historical_comparison_status": "PASS"},
                      {"historical_raw_output_differences_preserved": False}, {"full_reproducibility": "ATTESTED"},
                      {"new_native_build": "PASS"}, {"flash_authorized": True}, {"firmware_execution": "PASS"}):
            with self.subTest(patch=patch), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), profile=False, mutations={"prior_diagnostic": patch})
                self.assertEqual(steps["prior_diagnostic"]["status"], "FAIL")

    def test_profile_scope_and_input_bindings(self):
        for patch in ({"sdk_checkout": {}}, {"source_checkout": {}}, {"checkouts_unchanged": False}, {"physical": "PASS"},
                      {"profile": "C/Picolibc/-Os"}, {"optimization_variants": "PASS"}, {"comparison": {}}, {"builds": {}}):
            with self.subTest(patch=patch), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), mutations={"reproducible_profile": patch})
                self.assertEqual(steps["reproducible_profile"]["status"], "FAIL")
        for kw in ({"bad_input": True}, {"bad_specs": True}):
            with self.subTest(kw=kw), tempfile.TemporaryDirectory() as folder:
                steps, _ = self.fake(Path(folder).resolve(), **kw)
                self.assertEqual(steps["reproducible_profile"]["status"], "FAIL")

    def test_interruption_skips_later_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), interrupt="prior_diagnostic")
            self.assertEqual(tuple(invoked), batch.REQUIRED + batch.PRIOR)
            self.assertEqual(steps["reproducible_profile"]["reason"], "batch interrupted")

    def test_archive_manifest_and_no_overwrite(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _ = self.fake(root)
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
                    self.assertEqual(metadata, batch.bytes_digest(z.read(name)))
            with self.assertRaises(ValueError):
                batch.write_evidence(root, out, summary)

    def test_archive_missing_replaced_or_aliased_evidence(self):
        for variant in ("missing", "replaced", "directory", "related_changed"):
            with self.subTest(variant=variant), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, _ = self.fake(root)
                path = root / batch.PRIOR_RECEIPT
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

    def test_path_boundaries_and_missing_historical_child(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            src, sdk = root / "src", root / "sdk"
            src.mkdir()
            sdk.mkdir()
            prior, output = root / "missing-prior", root / "result.zip"
            self.assertEqual(batch.safe_paths(src, None, prior, output), (prior, output))
            self.assertEqual(batch.safe_paths(src, sdk, None, output), (None, output))
            for S, P, O in ((src, None, output), (None, src / "prior", output),
                            (None, prior, prior / "bad.zip"), (sdk, None, sdk / "bad.zip"),
                            (None, prior, src / "bad.zip"), (None, prior, Path("relative.zip"))):
                with self.subTest(S=S, P=P, O=O), self.assertRaises((ValueError, OSError)):
                    batch.safe_paths(src, S, P, O)


if __name__ == "__main__":
    unittest.main()
