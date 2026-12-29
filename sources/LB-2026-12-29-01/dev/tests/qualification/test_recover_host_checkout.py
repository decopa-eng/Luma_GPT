"""Inert local Git fixtures; not RuntimeRoot or product tests."""
import importlib.util
import json
from pathlib import Path
import subprocess
import shutil
import sys
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location("recover", Path(__file__).resolve().parents[2] / "tools/recover_host_checkout.py")
recover = importlib.util.module_from_spec(spec)
spec.loader.exec_module(recover)


class IntakeTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name).resolve()
        self.root = self.base / "source"
        self.root.mkdir()
        self.git("init", "-q")
        self.git("config", "user.name", "Fixture")
        self.git("config", "user.email", "fixture@example.invalid")
        self.git("config", "core.autocrlf", "false")
        (self.root / "x").write_bytes(b"original\n")
        (self.root / ".gitignore").write_text("ignored\n", encoding="utf-8")
        self.git("add", ".")
        self.git("commit", "-qm", "fixture")
        self.commit = self.git("rev-parse", "HEAD").strip().decode()
        self.tree = self.git("rev-parse", "HEAD^{tree}").strip().decode()

    def git(self, *args):
        return subprocess.check_output(["git", "-C", str(self.root), *args])

    def verify(self):
        return recover.verify(self.root, self.commit, self.tree)

    def test_exact_archive(self):
        entries = self.verify()
        archive = recover.export_source(self.root, self.base, entries)
        self.assertEqual(archive["files"], 2)
        with zipfile.ZipFile(self.base / archive["name"]) as z:
            self.assertEqual(z.read("x"), b"original\n")
            self.assertEqual(set(z.namelist()), {"x", ".gitignore"})

    def test_wrong_commit(self):
        with self.assertRaisesRegex(ValueError, "commit mismatch"):
            recover.verify(self.root, "0" * 40, self.tree)

    def test_wrong_tree(self):
        with self.assertRaisesRegex(ValueError, "tree mismatch"):
            recover.verify(self.root, self.commit, "0" * 40)

    def test_modified(self):
        (self.root / "x").write_bytes(b"changed")
        with self.assertRaises(ValueError):
            self.verify()

    def test_missing(self):
        (self.root / "x").unlink()
        with self.assertRaises(ValueError):
            self.verify()

    def test_extra(self):
        (self.root / "unexpected").touch()
        with self.assertRaises(ValueError):
            self.verify()

    def test_ignored(self):
        (self.root / "ignored").touch()
        with self.assertRaises(ValueError):
            self.verify()

    def test_masked(self):
        self.git("update-index", "--assume-unchanged", "x")
        with self.assertRaisesRegex(ValueError, "masked"):
            self.verify()

    def test_archive_changed_after_verification(self):
        entries = self.verify()
        (self.root / "x").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "changed during export"):
            recover.export_source(self.root, self.base, entries)

    def test_source_only_cli(self):
        out = self.base / "evidence"
        subprocess.run([sys.executable, spec.origin, "--checkout", str(self.root), "--output", str(out),
                        "--source-commit", self.commit, "--source-tree", self.tree, "--source-only"], check=True)
        receipt = json.loads((out / "receipt.json").read_text())
        self.assertEqual((receipt["source"], receipt["host"], receipt["native"]), ("VERIFIED", "NOT RUN", "NOT RUN"))

    @unittest.skipUnless(all(shutil.which(name) for name in ("g++", "clang++", "cmake", "ctest", "ninja")),
                         "two host compilers and CMake/Ninja required")
    def test_real_cli_orchestration_inert_project(self):
        unit = self.root / "tests/unit"
        unit.mkdir(parents=True)
        (unit / "main.cpp").write_text("int main() { return 0; }\n")
        (unit / "CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 3.21)\nproject(inert_fixture LANGUAGES CXX)\n"
            "include(CTest)\nset(CMAKE_EXPORT_COMPILE_COMMANDS ON)\n"
            "if(NOT LUMA_HOST_SANITIZERS)\nmessage(FATAL_ERROR missing_requested_option)\nendif()\n"
            "foreach(t runtime_control_test runtime_root_test mqtt_preset_root_test)\n"
            "add_executable(${t} main.cpp)\nadd_test(NAME ${t} COMMAND ${t})\nendforeach()\n")
        self.git("add", ".")
        self.git("commit", "-qm", "inert CMake fixture")
        out = self.base / "orchestrated"
        subprocess.run([sys.executable, spec.origin, "--checkout", str(self.root), "--output", str(out),
                        "--source-commit", self.git("rev-parse", "HEAD").strip().decode(),
                        "--source-tree", self.git("rev-parse", "HEAD^{tree}").strip().decode()], check=True)
        receipt = json.loads((out / "receipt.json").read_text())
        self.assertEqual((receipt["gcc_ctest_cases"], receipt["clang_ctest_cases"]), (3, 3))
        self.assertEqual(receipt["native"], "NOT RUN")

    def test_report_missing_duplicate_and_skip(self):
        report = self.base / "ctest.xml"
        for body in ('<testcase name="a"/>', '<testcase name="a"/><testcase name="a"/><testcase name="b"/>',
                     '<testcase name="a"/><testcase name="b"><skipped/></testcase>'):
            report.write_text('<testsuite>' + body + '</testsuite>')
            with self.assertRaises(ValueError):
                recover.verify_ctest_report(report, ("a", "b"))
        report.write_text('<testsuite><testcase name="a"/><testcase name="b"/></testsuite>')
        self.assertEqual(recover.verify_ctest_report(report, ("a", "b")), 2)


if __name__ == "__main__":
    unittest.main()
