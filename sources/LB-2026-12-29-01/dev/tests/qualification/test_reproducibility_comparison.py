#!/usr/bin/env python3
"""Inert fixtures for the comparison/guard only; no build or firmware run."""
import copy
import base64
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import run_reproducibility_comparison as r


def db(path, flags="-Os", other=""):
    return json.dumps([{"directory": str(path), "file": "/src/main.cpp",
                        "command": f"c++ -I{path}/config {flags} {other} -o foo.o",
                        "output": "foo.o"}]).encode()


def observed():
    return {"artifacts": {name: r.dig(name.encode()) for name in r.ARTIFACTS},
            "component_archives": {"esp-idf/main/libmain.a": r.dig(b"!<arch>\nabc")},
            "compile_db_path_view": {"sha256": "path-view", "rows": 1},
            "config_values": {"CONFIG_LIBC_PICOLIBC": "y"},
            "structure": {"compile": {"translation_units": 2}}}


class ComparisonTests(unittest.TestCase):
    def test_own_path_view_only(self):
        a, b = Path("/tmp/build-a"), Path("/tmp/build-b")
        na, nb = r.normalize_db(db(a), a), r.normalize_db(db(b), b)
        self.assertEqual(na["sha256"], nb["sha256"])
        self.assertEqual(na["replacements"], 2)
        self.assertNotEqual(r.dig(db(a)), r.dig(db(b)))
        self.assertNotEqual(na["sha256"], r.normalize_db(db(b, "-O2"), b)["sha256"])
        self.assertNotEqual(na["sha256"], r.normalize_db(db(b, other="-DTIME=1"), b)["sha256"])

    def test_db_mutants(self):
        p = Path("/tmp/build-a")
        for bad in [b"{}", b"[]", b'[{"file":"a","file":"b"}]',
                    b'[{"file":"a","directory":"b","command":"<EXACT_BUILD_ROOT>"}]',
                    b'[{"file":"a","directory":"b","command":"x","mystery":"y"}]']:
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                r.normalize_db(bad, p)

    def test_identical_selected_bytes_still_bounded(self):
        a = observed()
        c = r.compare(a, copy.deepcopy(a))
        self.assertEqual(c["byte_reproducibility"], "SELECTED_BYTES_EQUAL")
        self.assertEqual(c["full_reproducibility"], "NOT ATTESTED")
        self.assertTrue(c["same_inputs_observed"])
        self.assertFalse(c["timestamps_normalized"])

    def test_binary_difference_not_excused_by_path_view(self):
        a, b = observed(), observed()
        b["artifacts"][r.PROJECT + ".bin"] = r.dig(b"changed")
        c = r.compare(a, b)
        self.assertEqual(c["byte_reproducibility"], "SELECTED_BYTES_DIFFER")
        self.assertFalse(c["selected_image_bytes_equal"])
        self.assertTrue(c["compile_db_path_view_equal"])
        self.assertTrue(c["same_inputs_observed"])

    def test_missing_archive_and_config_drift(self):
        a, b = observed(), observed()
        b["component_archives"].clear()
        b["config_values"]["CONFIG_LIBC_PICOLIBC"] = "n"
        b["structure"]["compile"]["translation_units"] = 3
        c = r.compare(a, b)
        self.assertFalse(c["same_inputs_observed"])
        self.assertIn("CONFIG_LIBC_PICOLIBC", c["config_value_differences"])
        self.assertIn("compile", c["structural_input_differences"])
        self.assertIn("esp-idf/main/libmain.a", c["component_archive_differences"])
        self.assertEqual(c["byte_reproducibility"], "SELECTED_BYTES_DIFFER")

    def test_compile_db_difference_is_visible(self):
        a, b = observed(), observed()
        b["compile_db_path_view"]["sha256"] = "changed"
        b["artifacts"]["compile_commands.json"] = r.dig(b"changed")
        c = r.compare(a, b)
        self.assertFalse(c["compile_db_path_view_equal"])
        self.assertIn("compile_commands.json", c["raw_artifact_differences"])
        self.assertFalse(c["same_inputs_observed"])

    def test_response_file_drift_blocks_same_input_claim(self):
        a, b = observed(), observed()
        b["artifacts"]["toolchain/ldflags"] = r.dig(b"changed")
        c = r.compare(a, b)
        self.assertFalse(c["same_inputs_observed"])
        self.assertEqual(c["raw_response_file_differences"], ["toolchain/ldflags"])

    def test_opt_in_path_only_input_observation_keeps_raw_fail(self):
        a, b = observed(), observed()
        for obs in (a, b):
            obs["reproducible_profile"] = {"profile": r.PROFILE_REPRODUCIBLE,
                "resolved_config": {"CONFIG_APP_REPRODUCIBLE_BUILD": "y"},
                "generated_config_headers": {"config/sdkconfig.h": r.dig(b"header")},
                "source_date_epoch": None, "source_date_epoch_policy": "inherited, not manipulated"}
            obs["reproducible_inputs"] = {
                "toolchain/cxxflags": {"path_view_sha256": "same"},
                "toolchain/ldflags": {"path_view_sha256": "same"},
                "specs/picolibc.specs": {"raw": r.dig(b"same")}}
        b["artifacts"]["toolchain/cxxflags"] = r.dig(b"path difference")
        b["artifacts"][r.PROJECT + ".bin"] = r.dig(b"changed image")
        c = r.compare(a, b, reproducible=True)
        self.assertFalse(c["same_inputs_observed"])
        self.assertTrue(c["same_path_normalized_inputs_observed"])
        self.assertFalse(c["selected_image_bytes_equal"])
        self.assertEqual(c["byte_reproducibility"], "SELECTED_BYTES_DIFFER")
        for key in ("toolchain/cxxflags", "toolchain/ldflags", "specs/picolibc.specs"):
            mutant = copy.deepcopy(b)
            attr = "raw" if key.startswith("specs/") else "path_view_sha256"
            mutant["reproducible_inputs"][key][attr] = "genuine difference"
            self.assertFalse(r.compare(a, mutant, reproducible=True)["same_path_normalized_inputs_observed"])
        mutant = copy.deepcopy(b)
        mutant["compile_db_path_view"]["sha256"] = "drift"
        self.assertFalse(r.compare(a, mutant, reproducible=True)["same_path_normalized_inputs_observed"])
        mutant = copy.deepcopy(b)
        mutant["config_values"]["CONFIG_LIBC_PICOLIBC"] = "n"
        self.assertFalse(r.compare(a, mutant, reproducible=True)["same_path_normalized_inputs_observed"])
        mutant = copy.deepcopy(b)
        mutant["reproducible_profile"]["source_date_epoch"] = "1"
        self.assertFalse(r.compare(a, mutant, reproducible=True)["same_path_normalized_inputs_observed"])
        mutant = copy.deepcopy(b)
        mutant["reproducible_profile"]["generated_config_headers"]["config/sdkconfig.h"] = r.dig(b"changed")
        self.assertFalse(r.compare(a, mutant, reproducible=True)["same_path_normalized_inputs_observed"])

    def test_actual_opt_in_response_bytes_and_specs(self):
        with tempfile.TemporaryDirectory() as t:
            base = Path(t).resolve()
            views = []
            for label in ("repeat-a", "repeat-b"):
                build = base / label
                (build / "toolchain").mkdir(parents=True)
                (build / "specs").mkdir()
                response = f"-Os -specs={build}/specs/picolibc.specs\n".encode()
                (build / "toolchain/cxxflags").write_bytes(response)
                (build / "toolchain/ldflags").write_bytes(b"")
                (build / "specs/picolibc.specs").write_bytes(b"same specs")
                artifacts = {"toolchain/cxxflags": r.dig(response), "toolchain/ldflags": r.dig(b"")}
                view = r.reproducible_inputs(build, artifacts)
                self.assertEqual(base64.b64decode(view["toolchain/cxxflags"]["raw_base64"]), response)
                views.append(view)
            self.assertEqual(views[0]["toolchain/cxxflags"]["path_view_sha256"], views[1]["toolchain/cxxflags"]["path_view_sha256"])
            self.assertNotEqual(views[0]["toolchain/cxxflags"]["raw"], views[1]["toolchain/cxxflags"]["raw"])
            (build / "toolchain/cxxflags").write_bytes(response+b" -O2")
            with self.assertRaises(ValueError):
                r.reproducible_inputs(build, artifacts)


class FilesystemTests(unittest.TestCase):
    def test_artifact_inventory_digest_mutant(self):
        with tempfile.TemporaryDirectory() as t:
            root = Path(t).resolve()
            hashes = {}
            for name in r.ARTIFACTS:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                raw = db(root) if name == "compile_commands.json" else (b"CONFIG_KEY=y\n" if name == "sdkconfig" else b"bytes")
                path.write_bytes(raw)
                hashes[name] = r.sha(raw)
            result, _, config = r.checked_artifacts(root, hashes)
            self.assertEqual(len(result), len(hashes))
            self.assertEqual(config, {"CONFIG_KEY": "y"})
            (root / r.PROJECT).with_suffix(".bin").write_bytes(b"mutant")
            with self.assertRaises(ValueError):
                r.checked_artifacts(root, hashes)
            del hashes["sdkconfig"]
            with self.assertRaises(ValueError):
                r.checked_artifacts(root, hashes)

    def test_component_archive_inventory_and_magic(self):
        with tempfile.TemporaryDirectory() as t:
            root = Path(t).resolve()
            main = root / "esp-idf/main"
            main.mkdir(parents=True)
            archive = main / "libmain.a"
            archive.write_bytes(b"!<arch>\nitem")
            self.assertEqual(r.component_inventory(root), {"esp-idf/main/libmain.a": r.dig(archive.read_bytes())})
            archive.write_bytes(b"!<thin>\nitem")
            with self.assertRaises(ValueError):
                r.component_inventory(root)

    def test_output_boundary(self):
        with tempfile.TemporaryDirectory() as t:
            base = Path(t).resolve()
            root, sdk = base / "source", base / "sdk"
            root.mkdir(); sdk.mkdir()
            self.assertEqual(r.fresh_output(base / "results", root, sdk), base / "results")
            for invalid in (Path("relative"), root / "results", sdk / "results", root):
                with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                    r.fresh_output(invalid, root, sdk)


if __name__ == "__main__":
    unittest.main()
