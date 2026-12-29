"""Synthetic runner fixtures only; never uses a compiler, SDK or device."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_native_research_batch as batch

SOURCE = {"commit": "a" * 40, "tree": "b" * 40, "submodule_status": ""}
SDK = {"commit": "c" * 40, "tree": "d" * 40, "submodule_status": ""}


class ResearchBatchTest(unittest.TestCase):
    def fake(self, root, *, newlib_fails=False, comparison_report_missing=False,
             canonical_mutation=None, content_mutation=False, fail=(), interrupt=None,
             with_dsp=False, dsp_receipt=True, bad_dsp=False, wrong_image_status=False):
        invoked = {}

        def write(path, value):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps(value), encoding="utf-8")

        def runner(name, argv, folder, env, limit):
            invoked[name] = list(argv)
            out = folder / (name + ".stdout.log")
            out.write_text("fixture\n", encoding="utf-8")
            (folder / (name + ".stderr.log")).write_bytes(b"diagnostic\n")
            if name == "libc_comparison":
                build = folder / batch.C_BUILD
                build.mkdir(parents=True)
                report = {"status": "FAIL" if newlib_fails else "PASS", "checkouts_unchanged": True,
                          "source_checkout": SOURCE, "sdk_checkout": SDK,
                          "comparison": {"state": "NOT RUN" if newlib_fails else "OBSERVED"},
                          "profiles": {"picolibc": {"status": "PASS", "returncode": 0},
                                       "newlib": {"status": "FAIL" if newlib_fails else "PASS",
                                                  "returncode": 1 if newlib_fails else 0}}}
                if not comparison_report_missing:
                    write(folder / batch.LIBC_REPORT, report)
                hashes = {}
                for filename in batch.BOUNDED_PICOLIBC_FILES:
                    data = filename.encode()
                    (build / filename).write_bytes(data)
                    hashes[filename] = hashlib.sha256(data).hexdigest()
                receipt = {"schema": 1, "kind": "qualification-output-structural-audit-only", "target": "esp32",
                           "source_checkout": SOURCE, "sdk_checkout": SDK, "sha256": hashes,
                           "product_qualification": "NOT RUN", "reference_board_qualification": "NOT RUN",
                           "flash_authorized": False}
                if canonical_mutation:
                    receipt.update(canonical_mutation)
                write(folder / batch.C_RECEIPT, receipt)
                if content_mutation:
                    (build / "luma_qualification_not_product.bin").write_bytes(b"different")
                if not newlib_fails:
                    write(folder / batch.NEWLIB_RECEIPT, dict(receipt, libc_profile="newlib"))
                for variant in ("picolibc", "newlib"):
                    logs = folder / "libc" / variant
                    logs.mkdir(exist_ok=True)
                    (logs / "native.stdout.log").write_text("native build fixture", encoding="utf-8")
                    (logs / "native.stderr.log").write_bytes(b"")
                (build / "not_evidence.obj").write_bytes(b"fixture binary")
            elif name in batch.CANONICAL_DEPENDENT:
                write(out, {"source_commit": SOURCE["commit"], "source_tree": SOURCE["tree"],
                            "target": "esp32", "flash_authorized": False, "status": "PASS",
                            "direct_entered_header_edges": "PASS", "first_party_flat_closure_match": "PASS",
                            "content_coverage": "FAIL" if wrong_image_status else
                            "PASS (selected ELF section-mode bytes at image load addresses)"})
            elif name == "esp_dsp" and dsp_receipt:
                write(folder / batch.DSP_RECEIPT, {"schema": 1, "kind": "esp-dsp-qualification-compile-link-only",
                      "status": "PASS", "target": "esp32", "source_checkout": SOURCE, "sdk_checkout": SDK,
                      "dsp_checkout": {"commit": "0" * 40 if bad_dsp else batch.DSP_COMMIT,
                                       "tree": batch.DSP_TREE, "upstream_annotated_tag_object": batch.DSP_TAG},
                      "managed_component_manager": "disabled", "actual_backend_execution": "NOT RUN",
                      "physical": "NOT RUN", "flash_authorized": False})
                (folder / batch.DSP_BUILD / "not_evidence.elf").write_bytes(b"fixture binary")
            status = ("INTERRUPTED" if name == interrupt else "FAIL" if name in fail or
                      (name == "libc_comparison" and newlib_fails) else "PASS")
            return {"name": name, "status": status, "returncode": 0 if status == "PASS" else 1}

        steps = batch.execute_steps(root, root / "sdk", SOURCE, SDK, root, {},
                                    root / "esp-dsp-source" if with_dsp else None, runner)
        return steps, invoked

    def test_optional_dsp_absence_and_canonical_single_build_pair(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, invoked = self.fake(root)
            self.assertEqual(steps["esp_dsp"]["status"], "NOT RUN")
            self.assertEqual(steps["host"]["status"], "NOT RUN")
            self.assertEqual(steps["alternate_newlib_native_guards"]["status"], "NOT RUN")
            self.assertEqual(tuple(invoked), tuple(n for n in batch.REQUIRED if n != "canonical_picolibc_receipt"))
            self.assertEqual(invoked["libc_comparison"][-2:], ["--output", str(root / "libc")])
            self.assertEqual(steps["canonical_picolibc_receipt"]["receipt"], batch.C_RECEIPT)
            for name in batch.CANONICAL_DEPENDENT:
                command = invoked[name]
                self.assertEqual(command[command.index("--build") + 1], str(root / batch.C_BUILD))
            direct = invoked["native_direct_edges"]
            self.assertEqual(direct[direct.index("--native-log") + 1],
                             str(root / "libc/picolibc/native.stdout.log"))
            self.assertTrue(batch.batch_passed(steps, True, False))
            self.assertFalse(batch.batch_passed(steps, False, False))
            self.assertFalse(batch.batch_passed(steps, True, True))

    def test_failed_b_does_not_block_valid_c_or_dsp(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), newlib_fails=True, with_dsp=True)
            self.assertEqual(steps["libc_comparison"]["status"], "FAIL")
            self.assertEqual(steps["canonical_picolibc_receipt"]["status"], "PASS")
            for name in (*batch.CANONICAL_DEPENDENT, "esp_dsp"):
                self.assertEqual(steps[name]["status"], "PASS")
                self.assertIn(name, invoked)
            self.assertFalse(batch.batch_passed(steps, True, True))

    def test_missing_invalid_or_unbound_c_skips_only_c_audits(self):
        variants = ({"comparison_report_missing": True}, {"content_mutation": True},
                    {"canonical_mutation": {"source_checkout": {"commit": "wrong"}}},
                    {"canonical_mutation": {"libc_profile": "newlib"}},
                    {"canonical_mutation": {"flash_authorized": True}})
        for kwargs in variants:
            with self.subTest(kwargs=kwargs), tempfile.TemporaryDirectory() as folder:
                steps, invoked = self.fake(Path(folder).resolve(), with_dsp=True, **kwargs)
                self.assertEqual(steps["canonical_picolibc_receipt"]["status"], "FAIL")
                for name in batch.CANONICAL_DEPENDENT:
                    self.assertEqual(steps[name]["status"], "NOT RUN")
                    self.assertNotIn(name, invoked)
                self.assertEqual(steps["esp_dsp"]["status"], "PASS")
                self.assertFalse(batch.batch_passed(steps, True, True))

    def test_fixture_or_c_audit_failure_keeps_independent_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(),
                       fail=("fixture_libc_comparison", "native_guard"), wrong_image_status=True, with_dsp=True)
            self.assertEqual(steps["fixture_libc_comparison"]["status"], "FAIL")
            self.assertEqual(steps["native_guard"]["status"], "FAIL")
            self.assertEqual(steps["native_image_content"]["status"], "FAIL")
            for name in ("native_direct_edges", "native_symbols", "native_runtime_archives", "esp_dsp"):
                self.assertEqual(steps[name]["status"], "PASS")
                self.assertIn(name, invoked)
            self.assertFalse(batch.batch_passed(steps, True, True))

    def test_requested_dsp_without_exact_receipt_fails(self):
        for kwargs in ({"dsp_receipt": False}, {"bad_dsp": True}):
            with self.subTest(kwargs=kwargs), tempfile.TemporaryDirectory() as folder:
                steps, invoked = self.fake(Path(folder).resolve(), with_dsp=True, **kwargs)
                self.assertEqual(steps["esp_dsp"]["status"], "FAIL")
                self.assertIn("--esp-dsp", invoked["esp_dsp"])
                self.assertFalse(batch.batch_passed(steps, True, True))

    def test_interrupt_marks_unrun_and_does_not_continue(self):
        with tempfile.TemporaryDirectory() as folder:
            steps, invoked = self.fake(Path(folder).resolve(), interrupt="fixture_libc_comparison", with_dsp=True)
            self.assertEqual(steps["fixture_libc_comparison"]["status"], "INTERRUPTED")
            self.assertEqual(steps["libc_comparison"]["status"], "NOT RUN")
            self.assertEqual(steps["esp_dsp"]["reason"], "batch interrupted")
            self.assertNotIn("libc_comparison", invoked)
            self.assertFalse(batch.batch_passed(steps, True, True))

    def test_archive_only_explicit_logs_json_and_sha256(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _ = self.fake(root, with_dsp=True)
            self.assertTrue(batch.batch_passed(steps, True, True))
            (root / "not_evidence.stdout.log").write_text("extra", encoding="utf-8")
            target = root / "result.zip"
            summary = {"status": "PASS", "steps": steps}
            batch.write_evidence(root, target, summary)
            with zipfile.ZipFile(target) as archive:
                names = set(archive.namelist())
                self.assertIsNone(archive.testzip())
                self.assertIn(batch.C_RECEIPT, names)
                self.assertIn(batch.NEWLIB_RECEIPT, names)
                self.assertIn(batch.DSP_RECEIPT, names)
                self.assertIn("libc/picolibc/native.stdout.log", names)
                self.assertNotIn("not_evidence.stdout.log", names)
                self.assertFalse(any(name.endswith((".bin", ".elf", ".obj")) for name in names))
                manifest = json.loads(archive.read("sha256-manifest.json"))["files"]
                self.assertEqual(set(manifest), names - {"sha256-manifest.json"})
                for name, metadata in manifest.items():
                    raw = archive.read(name)
                    self.assertEqual(len(raw), metadata["bytes"])
                    self.assertEqual(hashlib.sha256(raw).hexdigest(), metadata["sha256"])
            with self.assertRaises(ValueError):
                batch.write_evidence(root, target, {})

    def test_untrustworthy_allowlisted_artifact_reports_archive_failure(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _ = self.fake(root)
            path = root / batch.C_RECEIPT
            path.unlink()
            path.mkdir()  # path is not an ordinary file
            summary = {"status": "PASS", "steps": steps}
            target = root / "result.zip"
            batch.write_evidence(root, target, summary)
            self.assertEqual(summary["status"], "FAIL")
            self.assertEqual(summary["archive_rejected_artifacts"], [batch.C_RECEIPT])
            with zipfile.ZipFile(target) as archive:
                self.assertNotIn(batch.C_RECEIPT, archive.namelist())
                self.assertEqual(json.loads(archive.read("summary.json"))["status"], "FAIL")


if __name__ == "__main__":
    unittest.main()
