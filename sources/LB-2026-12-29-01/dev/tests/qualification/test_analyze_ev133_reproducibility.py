#!/usr/bin/env python3
"""Inert fixtures for the retained-output diagnostic; no SDK/build execution."""
import base64
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import analyze_ev133_reproducibility as a
from test_native_image_content import (ordinary, image_bytes, elf_bytes,
                                       REV, MAXREV, RAM)


def ar_member(name, payload, timestamp=0):
    fields = (name.ljust(16), str(timestamp).ljust(12), "0".ljust(6), "0".ljust(6),
              "644".ljust(8), str(len(payload)).ljust(10), "`\n")
    return "".join(fields).encode("ascii") + payload + (b"\n" if len(payload) & 1 else b"")


def ar(*members):
    return b"!<arch>\n" + b"".join(ar_member(*m) for m in members)


def object_bytes(debug=b"aaa", data=b"keep"):
    raw = bytearray(elf_bytes([(".text", 0, data, 1, 6), (".debug_info", 0, debug, 1, 0)]))
    struct.pack_into("<H", raw, 16, 1)  # ET_REL instead of ET_EXEC
    return bytes(raw)


class DiagnosticsTests(unittest.TestCase):
    def test_response_actual_bytes_and_literal_view(self):
        pa, pb = Path("diagnostic-build-a").resolve(), Path("diagnostic-build-b").resolve()
        ra = f'-Os -specs="{pa}/specs/picolibc.specs" -I{pa}/config\n'.encode()
        rb = f'-Os -specs="{pb}/specs/picolibc.specs" -I{pb}/config\n'.encode()
        va, vb = a.response_view(ra, pa), a.response_view(rb, pb)
        self.assertEqual(base64.b64decode(va["raw_base64"]), ra)
        self.assertNotEqual(va["raw"], vb["raw"])
        self.assertEqual(va["diagnostic_sha256"], vb["diagnostic_sha256"])
        self.assertEqual(va["replacements"], 2)
        self.assertNotEqual(vb["diagnostic_sha256"], a.response_view(rb+b" -O2", pb)["diagnostic_sha256"])
        self.assertEqual(a.response_view(f"{pb}-extra".encode(), pb)["replacements"], 0)

    def test_response_refuses_unbounded_or_ambiguous_bytes(self):
        for raw in (b"x"*(a.MAX_RESPONSE+1), b"x\0", a.TOKEN):
            with self.subTest(raw=raw[:20]), self.assertRaises(ValueError):
                a.response_view(raw, Path("/tmp/build"))
        with self.assertRaises(ValueError):
            a.response_view(b"valid", Path("relative"))

    def test_app_image_content_and_descriptor_binding(self):
        elf, segments = ordinary()
        image = image_bytes(segments)
        receipt = {"resolved_min_revision": REV, "resolved_max_revision": MAXREV,
                   "image": a.verify_image(image, "esp32", REV, MAXREV, RAM)}
        result = a.app_observation(elf, image, receipt)
        self.assertEqual(result["appdesc"]["time_hex"], "00"*16)
        self.assertEqual(result["appdesc"]["image_elf_sha256_insertion"], a.sha(elf))
        self.assertEqual(result["image_coverage"]["section_count"], 3)
        self.assertEqual(len(result["image_segments"]["segments"]), 2)
        with self.assertRaises(ValueError):
            a.app_observation(elf, image, {**receipt, "image": {}})

    def test_elf_section_bytes_not_normalized(self):
        ea, eb = object_bytes(), object_bytes(debug=b"bbb")
        sa, sb = a.section_records(ea, 1), a.section_records(eb, 1)
        self.assertEqual(a.section_view(sa, "allocated"), a.section_view(sb, "allocated"))
        self.assertNotEqual(a.section_view(sa, "debug"), a.section_view(sb, "debug"))
        sc = a.section_records(object_bytes(data=b"fail"), 1)
        self.assertNotEqual(a.section_view(sa, "allocated"), a.section_view(sc, "allocated"))
        for raw, kind in ((ea[:-1], 1), (ea, 2), (b"garbage", 1)):
            with self.assertRaises(ValueError):
                a.section_records(raw, kind)

    def test_archive_member_metadata_and_elf_view(self):
        aa = ar(("/", b"symbols"), ("main.o/", object_bytes(), 0))
        bb = ar(("/", b"symbols"), ("main.o/", object_bytes(debug=b"bbb"), 1))
        c = a.compare_archive(aa, bb)
        self.assertEqual(c["member_header_different"], 1)
        self.assertEqual(c["member_payload_different"], 1)
        self.assertEqual(c["different_xtensa_object_payloads"], 1)
        self.assertEqual(c["object_allocated_section_views_different"], 0)
        self.assertEqual(c["object_debug_section_views_different"], 1)
        self.assertFalse(a.compare_archive(aa, ar(("other.o/", b"x")))["raw_member_names_in_order_equal"])
        for bad in (aa[:-1], b"!<thin>\n", ar(("#1/4", b"abcd"))):
            with self.assertRaises(ValueError):
                a.archive_members(bad)

    def test_bootloader_bounded_segments_and_checksum(self):
        _, segments = ordinary()
        image = image_bytes(segments)
        result = a.bootloader_segment_records(image)
        self.assertEqual(len(result["segments"]), len(segments))
        self.assertEqual(result["segments"][0]["sha256"], a.sha(segments[0][1]))
        for bad in (image[:-1], image[:24] + b"\xff"*8 + image[32:]):
            with self.assertRaises(ValueError):
                a.bootloader_segment_records(bad)

    def test_prior_report_digest_and_identity_gate(self):
        report = {"source_checkout": {"commit": a.PRIOR_COMMIT, "tree": a.PRIOR_TREE},
                  "sdk_checkout": {"commit": a.PRIOR_SDK, "tree": a.PRIOR_SDK_TREE},
                  "kind": "canonical-esp32-reproducibility-observation", "schema": 1,
                  "status": "FAIL", "checkouts_unchanged": True, "profile": "C/Picolibc/-Os",
                  "flash_authorized": False, "builds": {n: {} for n in a.REPEATS}}
        with tempfile.TemporaryDirectory() as t:
            root = Path(t).resolve()
            path = root / a.REPORT
            raw = json.dumps(report).encode()
            path.write_bytes(raw)
            with self.assertRaises(ValueError):
                a.read_prior_report(root)
            with patch.object(a, "PRIOR_REPORT", a.sha(raw)):
                self.assertEqual(a.read_prior_report(root), (report, a.dig(raw)))
            mutant = json.dumps({**report, "status": "PASS"}).encode()
            path.write_bytes(mutant)
            with patch.object(a, "PRIOR_REPORT", a.sha(mutant)), self.assertRaises(ValueError):
                a.read_prior_report(root)

    def test_raw_artifact_binding_and_path_output_boundary(self):
        with tempfile.TemporaryDirectory() as t:
            base = Path(t).resolve()
            root = base / "previous"; root.mkdir()
            (root / "item").write_bytes(b"expected")
            self.assertEqual(a.raw_bound(root, "item", 128, a.dig(b"expected")), b"expected")
            with self.assertRaises(ValueError):
                a.raw_bound(root, "item", 128, a.dig(b"different"))
            self.assertEqual(a.output_path(base / "fresh.json", root), base / "fresh.json")
            for path in (root / "fresh.json", Path("relative.json"), base / "fresh.txt"):
                with self.assertRaises(ValueError):
                    a.output_path(path, root)

    def test_full_synthetic_retained_pair_binding_and_missing_specs(self):
        """Exercise the 11/44 inventory path, not an SDK or device run."""
        with tempfile.TemporaryDirectory() as t:
            root = Path(t).resolve()
            report = {"source_checkout": {"commit": a.PRIOR_COMMIT, "tree": a.PRIOR_TREE},
                      "sdk_checkout": {"commit": a.PRIOR_SDK, "tree": a.PRIOR_SDK_TREE},
                      "builds": {}}
            elf, segments = ordinary(); image = image_bytes(segments)
            for label in a.REPEATS:
                build = root / label / "esp32"; build.mkdir(parents=True)
                raw = {k: b"dummy" for k in a.ARTIFACTS}
                raw.update({a.PROJECT + ".elf": elf, a.PROJECT + ".bin": image,
                    "bootloader/bootloader.bin": image, "toolchain/cxxflags": f"-specs={build}/specs/picolibc.specs".encode(),
                    "toolchain/ldflags": b"", "compile_commands.json": json.dumps([{
                        "file": "/src/main.cpp", "directory": str(build), "command": f"c++ -I{build}/config"}]).encode()})
                receipt = {"source_checkout": report["source_checkout"], "sdk_checkout": report["sdk_checkout"],
                    "target": "esp32", "flash_authorized": False, "product_qualification": "NOT RUN",
                    "sha256": {k: a.sha(v) for k,v in raw.items()}, "resolved_min_revision": REV,
                    "resolved_max_revision": MAXREV, "image": a.verify_image(image, "esp32", REV, MAXREV, RAM)}
                encoded = json.dumps(receipt).encode()
                for name, data in {**raw, "qualification_audit.json": encoded, "specs/picolibc.specs": b"same"}.items():
                    path = build / name; path.parent.mkdir(parents=True, exist_ok=True); path.write_bytes(data)
                (root/label/"native.stdout.log").write_bytes(b"pass")
                (root/label/"native.stderr.log").write_bytes(b"")
                arcs = {f"esp-idf/component{i}/libcomponent{i}.a": ar(("x.o/", object_bytes())) for i in range(44)}
                for name, data in arcs.items():
                    path = build/name; path.parent.mkdir(parents=True, exist_ok=True); path.write_bytes(data)
                report["builds"][label] = {"status": "PASS", "returncode": 0, "evidence": {
                    "receipt": a.dig(encoded), "artifacts": {k: a.dig(v) for k,v in raw.items()},
                    "logs": {"native.stdout.log": a.dig(b"pass"), "native.stderr.log": a.dig(b"")},
                    "compile_db_path_view": a.normalize_db(raw["compile_commands.json"], build),
                    "component_archives": {k: a.dig(v) for k,v in arcs.items()}}}
            left, right = (a.collect(root, report, label) for label in a.REPEATS)
            self.assertEqual(len(left["artifacts"]), 11)
            self.assertEqual(left["response_views"]["toolchain/cxxflags"]["diagnostic_sha256"],
                             right["response_views"]["toolchain/cxxflags"]["diagnostic_sha256"])
            self.assertTrue(a.supplemental_specs_equal(left["generated_specs_supplemental"], right["generated_specs_supplemental"]))
            self.assertEqual(a.archive_observations(root, report)["count"], 44)
            (root/a.REPEATS[1]/"esp32/specs/picolibc.specs").unlink()
            absent = a.collect(root, report, a.REPEATS[1])["generated_specs_supplemental"]
            self.assertEqual(absent["status"], "NOT ATTESTED")
            self.assertIsNone(a.supplemental_specs_equal(left["generated_specs_supplemental"], absent))
            (root/a.REPEATS[1]/"esp32/toolchain/cxxflags").write_bytes(b"altered")
            with self.assertRaises(ValueError):
                a.collect(root, report, a.REPEATS[1])
            (root/a.REPEATS[1]/"esp32/esp-idf/component43/libcomponent43.a").write_bytes(b"altered")
            with self.assertRaises(ValueError):
                a.archive_observations(root, report)


if __name__ == "__main__":
    unittest.main()
