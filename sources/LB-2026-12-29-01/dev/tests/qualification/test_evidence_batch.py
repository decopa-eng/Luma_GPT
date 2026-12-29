"""Inert fixture checks: no SDK, firmware, installation or board access."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_evidence_batch as batch


class EvidenceBatchTest(unittest.TestCase):
    def test_independent_failure_and_explicit_artifacts(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            scratch = root / "scratch"
            scratch.mkdir()
            called = []

            def runner(name, command, path, env, limit):
                called.append(name)
                (path / (name + ".stdout.log")).write_text(name + "\n", encoding="utf-8")
                (path / (name + ".stderr.log")).write_bytes(b"diagnostic\n")
                if name == "host":
                    (path / "host").mkdir()
                    with zipfile.ZipFile(path / batch.HOST_ARCHIVE, "x") as archive:
                        archive.writestr("host_fixture.json", "{}")
                    (path / "host" / "test-executable").write_bytes(b"not evidence")
                return {"name": name, "status": "PASS" if name == "host" else "FAIL",
                        "returncode": 0 if name == "host" else 7}

            steps = batch.execute_steps(root, root / "sdk", "a" * 40, scratch, 3, {}, runner)
            self.assertEqual(called, ["toolchain", "native", "host"])
            self.assertEqual(steps["native_guard"]["status"], "NOT RUN")
            self.assertEqual(steps["host"]["status"], "PASS")
            self.assertEqual(steps["native"]["returncode"], 7)
            output = root / "evidence.zip"
            batch.write_evidence(scratch, output, {"status": "FAIL", "steps": steps})
            with zipfile.ZipFile(output) as archive:
                files = set(archive.namelist())
                self.assertIn(batch.HOST_ARCHIVE, files)
                self.assertNotIn(batch.NATIVE_RECEIPT, files)
                self.assertNotIn("host/test-executable", files)
                self.assertEqual(archive.read("native.stderr.log"), b"diagnostic\n")
                summary = json.loads(archive.read("summary.json"))
                self.assertEqual(summary["steps"]["native_guard"]["status"], "NOT RUN")
                hashes = json.loads(archive.read("sha256-manifest.json"))["files"]
                self.assertEqual(set(hashes), files - {"sha256-manifest.json"})
                for name, metadata in hashes.items():
                    raw = archive.read(name)
                    self.assertEqual(metadata["sha256"], hashlib.sha256(raw).hexdigest())
                    self.assertEqual(metadata["bytes"], len(raw))
            with self.assertRaises(batch.Rejected):
                batch.write_evidence(scratch, output, {})

    def test_no_guard_without_native_receipt(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            def runner(name, *_):
                return {"name": name, "status": "PASS", "returncode": 0}
            steps = batch.execute_steps(root, root / "sdk", "b" * 40, root, 1, {}, runner)
            self.assertEqual(steps["native"]["status"], "FAIL")
            self.assertEqual(steps["native_guard"]["status"], "NOT RUN")
            self.assertEqual(steps["host"]["status"], "FAIL")

    def focused_fixture(self, root, fail=(), support="PASS", partial="PASS",
                        has_support=True, has_native_receipt=True, interrupt=None):
        """Inert runner; writes synthetic evidence, never runs any command."""
        called = {}
        def runner(name, command, path, env, limit):
            called[name] = command
            out = path / (name + ".stdout.log")
            err = path / (name + ".stderr.log")
            out.write_text(name + "\n", encoding="utf-8")
            err.write_bytes(b"")
            if name == "toolchain":
                value = {"partial_candidate_result": partial}
                if has_support:
                    value["xtensa_support_file_provenance"] = {"status": support}
                out.write_text(json.dumps(value), encoding="utf-8")
            if name == "native" and has_native_receipt:
                (path / "esp32").mkdir()
                (path / batch.NATIVE_RECEIPT).write_text("{}", encoding="utf-8")
                (path / "esp32" / "not_evidence.obj").write_bytes(b"fixture executable")
            status = "INTERRUPTED" if name == interrupt else "FAIL" if name in fail else "PASS"
            return {"name": name, "status": status, "returncode": 0 if status == "PASS" else 7}
        steps = batch.execute_steps(root, root / "sdk", "c" * 40, root, 3, {}, runner,
                                    profile="native-increment")
        return steps, called

    def test_focused_required_set_and_explicit_full_host_not_run(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, called = self.focused_fixture(root)
            self.assertEqual(tuple(called), batch.NATIVE_INCREMENT_STEPS)
            self.assertEqual(steps["host"]["status"], "NOT RUN")
            self.assertNotIn("host", called)
            self.assertTrue(batch.profile_passed("native-increment", steps, True))
            self.assertFalse(batch.profile_passed("full", steps, True))
            self.assertFalse(batch.profile_passed("native-increment", steps, False))
            missing = dict(steps)
            del missing["native_symbols"]
            self.assertFalse(batch.profile_passed("native-increment", missing, True))
            self.assertIn("--xtensa-support", called["toolchain"])
            self.assertEqual(steps["toolchain"]["partial_candidate_result"], "PASS")
            self.assertEqual(steps["toolchain"]["xtensa_support_file_provenance"], "PASS")
            direct = called["native_direct_edges"]
            self.assertEqual(direct[direct.index("--native-log") + 1],
                             str(root / "native.stdout.log"))
            self.assertEqual(direct[direct.index("--native-stderr") + 1],
                             str(root / "native.stderr.log"))
            self.assertEqual(direct[direct.index("--sdk") + 1], str(root / "sdk"))
            self.assertIn("--source-commit", called["native_symbols"])
            for name, path in batch.FIXTURES:
                self.assertEqual(called[name][1:3], ["-B", str(root / path)])

    def test_focused_support_file_failure_not_hidden_by_legacy_exit(self):
        for kwargs in ({"support": "INCOMPLETE_OR_FAIL"}, {"has_support": False},
                       {"partial": "INCOMPLETE_OR_FAIL"}):
            with self.subTest(kwargs=kwargs), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, called = self.focused_fixture(root, **kwargs)
                self.assertEqual(steps["toolchain"]["status"], "FAIL")
                self.assertEqual(steps["toolchain"]["returncode"], 0)
                self.assertIn("reason", steps["toolchain"])
                self.assertEqual(steps["native"]["status"], "PASS")
                self.assertIn("native_symbols", called)
                self.assertFalse(batch.profile_passed("native-increment", steps, True))

    def test_focused_native_failure_blocks_every_native_dependent_only(self):
        for kwargs in ({"fail": ("native",)}, {"has_native_receipt": False}):
            with self.subTest(kwargs=kwargs), tempfile.TemporaryDirectory() as folder:
                root = Path(folder).resolve()
                steps, called = self.focused_fixture(root, **kwargs)
                self.assertEqual(steps["native"]["status"], "FAIL")
                for name in batch.NATIVE_DEPENDENT:
                    self.assertEqual(steps[name]["status"], "NOT RUN")
                    self.assertEqual(steps[name]["reason"], "native did not pass")
                    self.assertNotIn(name, called)
                self.assertFalse(batch.profile_passed("native-increment", steps, True))

    def test_focused_failed_fixture_or_guard_does_not_block_independent_checks(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, called = self.focused_fixture(root, fail=("fixture_native_symbols", "native_guard"))
            for name in ("native", "native_direct_edges", "native_symbols"):
                self.assertEqual(steps[name]["status"], "PASS")
                self.assertIn(name, called)
            self.assertFalse(batch.profile_passed("native-increment", steps, True))

    def test_focused_interrupted_records_unrun_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, called = self.focused_fixture(root, interrupt="fixture_native_direct_edges")
            self.assertEqual(steps["fixture_native_direct_edges"]["status"], "INTERRUPTED")
            self.assertEqual(steps["native"]["status"], "NOT RUN")
            self.assertNotIn("native", called)
            self.assertEqual(steps["native_symbols"]["reason"], "batch interrupted")
            self.assertFalse(batch.profile_passed("native-increment", steps, True))

    def test_focused_archive_allowlist_and_hashes(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            steps, _ = self.focused_fixture(root)
            (root / "extra.stdout.log").write_text("not allowlisted", encoding="utf-8")
            output = root / "focused.zip"
            batch.write_evidence(root, output, {"status": "PASS", "steps": steps,
                                                "profile": "native-increment"})
            with zipfile.ZipFile(output) as archive:
                files = set(archive.namelist())
                self.assertIn("native_direct_edges.stdout.log", files)
                self.assertIn("native_symbols.stderr.log", files)
                self.assertIn("fixture_sdk_abi_probe.stdout.log", files)
                self.assertNotIn("extra.stdout.log", files)
                self.assertNotIn(batch.HOST_ARCHIVE, files)
                self.assertNotIn("esp32/not_evidence.obj", files)
                hashes = json.loads(archive.read("sha256-manifest.json"))["files"]
                self.assertEqual(set(hashes), files - {"sha256-manifest.json"})
                for name, metadata in hashes.items():
                    self.assertEqual(metadata["sha256"], hashlib.sha256(archive.read(name)).hexdigest())

    @unittest.skipUnless(sys.platform == "linux", "Linux subprocess group test")
    def test_actual_stdout_and_stderr_exit_status(self):
        with tempfile.TemporaryDirectory() as folder:
            scratch = Path(folder).resolve()
            step = batch.run_step("fixture", [sys.executable, "-c",
                                  "import sys; print('out'); print('err', file=sys.stderr); sys.exit(7)"],
                                  scratch, {}, 10)
            self.assertEqual(step["status"], "FAIL")
            self.assertEqual(step["returncode"], 7)
            self.assertEqual((scratch / step["stdout"]).read_text(), "out\n")
            self.assertEqual((scratch / step["stderr"]).read_text(), "err\n")


if __name__ == "__main__":
    unittest.main()
