"""Inert fixtures for host batch evidence accounting; no host/native build."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

TOOLS = Path(__file__).resolve().parents[2] / "tools"
spec = importlib.util.spec_from_file_location("host_batch", TOOLS / "run_host_qualification.py")
batch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(batch)


def blob(data):
    return hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()


def record(path, data=b"fixture", mode="100644", kind="blob"):
    return f"{mode} {kind} {blob(data)}\t{path}".encode() + b"\0"


class HostEvidenceTests(unittest.TestCase):
    def test_tree_snapshot_exact_identity(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d).resolve()
            source = root / "source"
            target = root / "target"
            source.mkdir()
            target.mkdir()
            (source / "a").mkdir()
            data = b"fixture\n"
            (source / "a" / "input.txt").write_bytes(data)
            rows = batch.tree_rows(record("a/input.txt", data))
            batch.copy_verified(source, target, rows)
            self.assertEqual((target / "a" / "input.txt").read_bytes(), data)
            (source / "a" / "input.txt").write_bytes(b"changed")
            with self.assertRaisesRegex(batch.Rejected, "tracked blob mismatch"):
                batch.copy_verified(source, None, rows)

    def test_bad_tree_records_rejected(self):
        cases = [record("../escape"), record("a/../escape"), record("/absolute"),
                 record("a\\b"), record(".git/config"), record("a//b"),
                 record("a", mode="120000"), record("a", mode="160000", kind="commit"),
                 record("again") + record("again"), record("a")[:-1]]
        for raw in cases:
            with self.subTest(raw=raw), self.assertRaises(batch.Rejected):
                batch.tree_rows(raw)

    def test_registry_partition_is_disjoint_complete(self):
        names = ["render_test", "guard_fixture", "effect_mutants", "guard_mutants", "core_test"]
        registry = {"kind": "ctestInfo", "tests": [{"name": n} for n in names]}
        selected = batch.registry_names(registry)
        groups = batch.group_names(selected)
        self.assertEqual(groups, {"normal": ["render_test", "core_test"], "guard": ["guard_fixture"],
                                  "mutation": ["effect_mutants", "guard_mutants"]})
        self.assertCountEqual([n for group in groups.values() for n in group], names)

    def test_registry_invalid_names_and_duplicates(self):
        for rows in ([{"name": "name"}, {"name": "name"}], [{"name": "x|y"}], [], [{"name": 8}]):
            with self.subTest(rows=rows), self.assertRaises(batch.Rejected):
                batch.registry_names({"kind": "ctestInfo", "tests": rows})

    def junit(self, xml, expected):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "results.xml"
            p.write_text(xml, encoding="utf-8")
            return batch.junit_check(p, expected)

    def test_junit_exact_success(self):
        proof = self.junit('<testsuite><testcase name="a" status="run"/><testcase name="b"/></testsuite>',
                           ["b", "a"])
        self.assertEqual(proof, {"expected": 2, "observed": 2, "passed": 2, "not_passed": []})

    def test_junit_fail_and_skip_not_pass(self):
        proof = self.junit('<testsuite><testcase name="a"><failure/></testcase>'
                           '<testcase name="b" status="notrun"/><testcase name="c"><skipped/>'
                           '</testcase><testcase name="d"/></testsuite>', ["a", "b", "c", "d"])
        self.assertEqual(proof["passed"], 1)
        self.assertEqual(proof["not_passed"], ["a", "b", "c"])

    def test_junit_missing_unexpected_duplicate_and_invalid(self):
        for text in ('<testsuite/>', '<testsuite><testcase name="other"/></testsuite>',
                     '<testsuite><testcase name="a"/><testcase name="a"/></testsuite>', 'not XML'):
            with self.subTest(text=text), self.assertRaises(batch.Rejected):
                self.junit(text, ["a"])

    def test_environment_keeps_host_path_drops_target_flags(self):
        with patch.dict(os.environ, {"PATH": "inert", "IDF_PATH": "x", "CC": "target", "CXXFLAGS": "bad",
                                     "ASAN_OPTIONS": "hide", "CPATH": "target"}, clear=True):
            env = batch.environment()
            self.assertEqual(env, {"PATH": "inert", "PYTHONDONTWRITEBYTECODE": "1", "LC_ALL": "C"})

    def test_zip_contains_only_evidence_and_exact_hashes(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            evidence = root / "evidence"
            evidence.mkdir()
            files = {"status.json": json.dumps({"kind": "inert"}).encode(), "run.log": b"fixture"}
            for name, data in files.items():
                (evidence / name).write_bytes(data)
            archive = root / "evidence.zip"
            batch.evidence_zip(evidence, archive)
            with zipfile.ZipFile(archive) as z:
                self.assertEqual(set(z.namelist()), set(files) | {"SHA256SUMS"})
                self.assertIsNone(z.testzip())
                manifest = z.read("SHA256SUMS").decode()
                for name, data in files.items():
                    self.assertIn(f"{hashlib.sha256(data).hexdigest()}  {name}\n", manifest)
                    self.assertEqual(z.read(name), data)


if __name__ == "__main__":
    unittest.main(verbosity=2)
