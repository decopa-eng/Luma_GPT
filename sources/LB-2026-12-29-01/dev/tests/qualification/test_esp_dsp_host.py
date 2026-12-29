#!/usr/bin/env python3
"""Synthetic input/receipt guard fixtures only; no compiler or vendor execution."""
import json
import base64
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from qualify_esp_dsp_host import (NAMES, SHIMS, BASE, MAX_DEPFILE, Rejected, dep_paths, observe_dependencies,
                                 parse_result, paths, pinned_headers, ROOT, sha)


def synthetic():
    # Synthetic control, not runtime evidence or measured values.
    return {
        "schema": 1, "n": 512, "max_input_component": 8192, "tolerance_lsb": 24,
        "vectors": [{"name": name, "max_error_lsb": 0, "output_fnv1a64": "0"*16,
                     "repeat_equal": True} for name in NAMES],
        "caller_owned": {"memalign_calls": 0, "free_calls": 0,
                         "repeat_init_retains_table": True, "deinit_retains_pointer_and_size": True},
        "vendor_owned": {"memalign_calls": 1, "free_calls": 1,
                         "allocated_bytes": 1024, "alignment": 16},
        "invalid_length_and_uninitialized": True, "canaries": True,
        "independent_bit_reversal": True, "status": "PASS",
    }


class HostAnsiFixtures(unittest.TestCase):
    def test_result_control(self):
        result = synthetic()
        self.assertEqual(parse_result(json.dumps(result)), result)

    def test_result_mutants(self):
        for key, value in (("n", 1024), ("max_input_component", 32767), ("tolerance_lsb", 25),
                           ("canaries", False), ("independent_bit_reversal", False), ("status", "FAIL")):
            with self.subTest(key=key):
                result = synthetic()
                result[key] = value
                with self.assertRaises(Rejected):
                    parse_result(json.dumps(result))
        for value in (24.01, -1, True, float("nan"), float("inf")):
            with self.subTest(error=value):
                result = synthetic()
                result["vectors"][0]["max_error_lsb"] = value
                with self.assertRaises(Rejected):
                    parse_result(json.dumps(result))
        for key, value in (("name", "wrong"), ("repeat_equal", False), ("output_fnv1a64", "xxx")):
            result = synthetic()
            result["vectors"][0][key] = value
            with self.assertRaises(Rejected):
                parse_result(json.dumps(result))
        result = synthetic()
        result["vectors"].pop()
        with self.assertRaises(Rejected):
            parse_result(json.dumps(result))

    def test_duplicate_json_key(self):
        raw = json.dumps(synthetic()).replace('"schema": 1', '"schema": 1, "schema": 1')
        with self.assertRaises(Rejected):
            parse_result(raw)

    def test_lifecycle_mutants(self):
        result = synthetic()
        result["caller_owned"]["free_calls"] = 1
        with self.assertRaises(Rejected):
            parse_result(json.dumps(result))
        result = synthetic()
        result["vendor_owned"]["allocated_bytes"] = 2048
        with self.assertRaises(Rejected):
            parse_result(json.dumps(result))

    def test_dependency_syntax(self):
        self.assertEqual(dep_paths("x.o: /path/a.c \\\n /path/b\\ c.h\n"),
                         [Path("/path/a.c"), Path("/path/b c.h")])
        for bad in ("x.o:\n", "x.o: \n", "x.o: /x $bad\n", "x.o: /x\ny.o: /y\n",
                    "x.o: '/x'\n", 'x.o: "/x"\n', "x.o: /x\\y\n", "x.o: /x#y\n"):
            with self.subTest(bad=bad), self.assertRaises(Rejected):
                dep_paths(bad)

    def test_duplicate_make_prerequisites(self):
        # Synthetic legal GCC Make syntax, not reconstructed EV132 raw .d.
        self.assertEqual(dep_paths("x.o: /path/a.c /path/b\\ c.h \\\n /path/b\\ c.h /path/a.c\n"),
                         [Path("/path/a.c"), Path("/path/b c.h"),
                          Path("/path/b c.h"), Path("/path/a.c")])

    def test_dependency_audit(self):
        # The sandbox's system temp can contain a literal '#' which this
        # strict Make dependency parser deliberately rejects.
        with tempfile.TemporaryDirectory(prefix="host-ansi-fixture-", dir=ROOT) as td:
            root = Path(td).resolve()
            src, dsp, shim = (root / name for name in ("src", "esp-dsp", "shim"))
            for p in (src, dsp, shim):
                p.mkdir()
            header = dsp / "vendor.h"
            header.write_bytes(b"vendor fixture")
            first = src / "source.cpp"
            first.write_bytes(b"first-party fixture")
            header_shim = shim / "sdkconfig.h"
            header_shim.write_bytes(SHIMS[header_shim.name])
            dep = root / "probe.d"
            def set_dep(*items):
                # Compiler paths are slash-delimited; shlex handles escaped spaces.
                dep.write_text("probe.o: " + " ".join(x.as_posix().replace(" ", "\\ ") for x in items) + "\n",
                               encoding="utf-8")
            set_dep(header, first, header_shim, header, header_shim, first)
            v = {"vendor.h": {"sha256": sha(header.read_bytes())}}
            f = {"source.cpp": {"sha256": sha(first.read_bytes())}}
            expected = ["vendor/vendor.h", "source/source.cpp", "shim/sdkconfig.h"]
            counts = {}
            self.assertEqual(set(observe_dependencies(dep, expected, src, dsp, shim, v, f, counts)), set(expected))
            self.assertEqual(counts, dict.fromkeys(expected, 2))
            with self.assertRaises(Rejected):
                observe_dependencies(dep, expected + ["vendor/missing.h"], src, dsp, shim, v, f)
            header.write_bytes(b"tampered")
            with self.assertRaises(Rejected):
                observe_dependencies(dep, expected, src, dsp, shim, v, f)
            header.write_bytes(b"vendor fixture")
            unknown = dsp / "unknown.h"
            unknown.write_text("untracked")
            set_dep(header, first, header_shim, unknown, unknown)
            with self.assertRaises(Rejected):
                observe_dependencies(dep, expected, src, dsp, shim, v, f)
            set_dep(header, first, header_shim, header_shim)
            header_shim.write_bytes(b"tampered")
            with self.assertRaises(Rejected):
                observe_dependencies(dep, expected, src, dsp, shim, v, f)

    def test_raw_dependency_log_before_rejection(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            dep = root / "raw.d"
            for raw, encoding in ((b"x.o: \r\n", "utf-8"), (b"x.o: \xff\n", "base64")):
                dep.write_bytes(raw)
                log = StringIO()
                with redirect_stdout(log), self.assertRaises(Rejected):
                    observe_dependencies(dep, [], root, root, root, {}, {})
                prefix = "host ANSI depfile: "
                self.assertTrue(log.getvalue().startswith(prefix))
                record = json.loads(log.getvalue().removeprefix(prefix))
                self.assertEqual(record["encoding"], encoding)
                self.assertEqual(record["bytes"], len(raw))
                self.assertEqual(record["sha256"], sha(raw))
                restored = (record["contents"].encode("utf-8") if encoding == "utf-8"
                            else base64.b64decode(record["contents"]))
                self.assertEqual(restored, raw)
            dep.write_bytes(b"x" * (MAX_DEPFILE + 1))
            log = StringIO()
            with redirect_stdout(log), self.assertRaises(Rejected):
                observe_dependencies(dep, [], root, root, root, {}, {})
            self.assertEqual(log.getvalue(), "")

    def test_invalid_pinned_headers(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            f = root / "modules/fft/include/dsps_fft2r.h"
            f.parent.mkdir(parents=True)
            f.write_bytes(b"not pinned upstream bytes")
            with self.assertRaises(Rejected):
                pinned_headers(root)

    def test_output_paths_and_profile(self):
        self.assertIn("-fsanitize=address,undefined", BASE)
        self.assertIn("-fno-sanitize-recover=all", BASE)
        self.assertNotIn("-ffast-math", BASE)
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            dsp = root / "esp-dsp"
            dsp.mkdir()
            out = root / "receipt.json"
            paths(ROOT, dsp, out)
            out.write_text("previous evidence", encoding="utf-8")
            with self.assertRaises(Rejected):
                paths(ROOT, dsp, out)
            with self.assertRaises(Rejected):
                paths(ROOT, dsp, dsp / "receipt.json")
            with self.assertRaises(Rejected):
                paths(ROOT, dsp, root / "not_json.txt")


if __name__ == "__main__":
    unittest.main()
