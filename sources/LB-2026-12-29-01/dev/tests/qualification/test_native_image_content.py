#!/usr/bin/env python3
"""Inert synthetic ELF/image coverage fixtures; no SDK tools or board run."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/architecture_guard"))
import native_image_content as audit

APP = 0x3f400020
RAM = 0x40080000
FLASH = 0x400d0020
REV = 300
MAXREV = 399


def padded(data):
    return data + bytes((-len(data)) % 4)


def description(size=256, field=bytes(32)):
    data = bytearray(size)
    struct.pack_into("<I", data, 0, audit.DESC_MAGIC)
    data[audit.DESC_SHA_OFFSET:audit.DESC_SHA_OFFSET+32] = field
    return bytes(data)


def elf_bytes(specs):
    """Minimal ELF32 fixture with bounded program headers and section names."""
    names = b"\0.shstrtab\0"
    rows = []
    ph = []
    phcount = sum(kind != 8 for _, _, _, kind, _ in specs)
    raw = bytearray(52 + 32*phcount)
    for name, addr, content, kind, flags in specs:
        noff = len(names)
        names += name.encode()+b"\0"
        off = len(raw)
        size = len(content)
        if kind != 8:
            raw.extend(content)
            ph.append((1, off, addr, addr, size, size, 5 if flags & 4 else 4, 1))
        rows.append((noff, kind, flags, addr, off, size, 0, 0, 1, 0))
    str_off = len(raw)
    raw.extend(names)
    shoff = len(raw)
    raw.extend(bytes(40))
    for s in rows:
        raw.extend(struct.pack("<10I", *s))
    raw.extend(struct.pack("<10I", 1, 3, 0, 0, str_off, len(names), 0, 0, 1, 0))
    ident = b"\x7fELF\x01\x01\x01"+bytes(9)
    raw[:52] = ident + struct.pack("<HHIIIIIHHHHHH", 2, 94, 1, RAM, 52, shoff, 0,
                                   52, 32, phcount, 40, len(rows)+2, len(rows)+1)
    for i, p in enumerate(ph):
        struct.pack_into("<8I", raw, 52+32*i, *p)
    return bytes(raw)


def image_bytes(segments):
    """Serialize explicit segment fixtures, independently recompute checksum/hash."""
    raw = bytearray(24)
    raw[:4] = bytes([0xe9, len(segments), 0, 0x20])
    struct.pack_into("<I", raw, 4, RAM)
    struct.pack_into("<HH", raw, 15, REV, MAXREV)
    raw[23] = 1
    checksum = 0xef
    for address, content in segments:
        assert len(content) % 4 == 0
        raw.extend(struct.pack("<II", address, len(content)))
        raw.extend(content)
        for byte in content:
            checksum ^= byte
    raw.extend(bytes((15-len(raw)) % 16))
    raw.append(checksum)
    raw.extend(hashlib.sha256(raw).digest())
    return bytes(raw)


def patched_desc(elf, desc):
    return desc[:144] + hashlib.sha256(elf).digest() + desc[176:]


def ordinary(*, extra=(), field=bytes(32)):
    desc = description(field=field)
    rodata = b"hello"
    text = b"\x01\x02\x03\x04abcd1234"
    specs = [(audit.APPDESC, APP, desc, 1, 2),
             (".flash.rodata", APP+len(desc), rodata, 1, 2),
             (".iram0.text", RAM, text, 1, 6),
             (".dram0.bss", 0x3ffb0000, bytes(48), 8, 3)]
    elf = elf_bytes(specs + list(extra))
    return elf, [(APP, patched_desc(elf, desc)+padded(rodata)), (RAM, text)]


class NativeImageContentTests(unittest.TestCase):
    def assert_rejected(self, elf, segs, reason):
        with self.assertRaisesRegex(audit.Rejected, reason):
            audit.compare(elf, image_bytes(segs), REV, MAXREV)

    def test_merge_word_padding_and_descriptor(self):
        elf, segments = ordinary()
        result = audit.compare(elf, image_bytes(segments), REV, MAXREV)
        self.assertEqual(result["section_count"], 3)
        self.assertEqual(result["byte_totals"], {"section_bytes": 273, "word_padding_bytes": 3,
                                                  "mmu_tail_zero_bytes": 0, "mmu_alignment_zero_bytes": 0})
        self.assertEqual(result["unchanged_elf_section_bytes"], 241)
        self.assertEqual(result["omitted_allocated_nobits"][0]["bytes"], 48)
        self.assertEqual(result["appdesc_elf_sha256_patch"]["value"], audit.sha(elf))

    def test_ram_split(self):
        elf, segs = ordinary()
        data = segs[-1][1]
        result = audit.compare(elf, image_bytes([segs[0], (RAM, data[:4]), (RAM+4, data[4:])]), REV, MAXREV)
        self.assertEqual(result["segment_count"], 3)
        self.assertEqual(result["byte_totals"]["section_bytes"], 273)

    def flash_fixture(self):
        code = b"flash-code!!"
        elf, segs = ordinary(extra=[(".flash.text", FLASH, code, 1, 6)])
        pos = 24+8+len(segs[0][1])
        align = (FLASH % audit.PAGE - pos - 16) % audit.PAGE
        return elf, [segs[0], (0, bytes(align)), (FLASH, padded(code)), segs[1]]

    def test_zero_mmu_alignment(self):
        elf, segs = self.flash_fixture()
        result = audit.compare(elf, image_bytes(segs), REV, MAXREV)
        self.assertGreater(result["byte_totals"]["mmu_alignment_zero_bytes"], 0)
        self.assertEqual(result["segments"][2]["data_offset"] % audit.PAGE, FLASH % audit.PAGE)

    def test_flash_end_page_adjustment(self):
        desc = description(audit.PAGE-16)
        code = b"IRAM"
        elf = elf_bytes([(audit.APPDESC, APP, desc, 1, 2), (".iram0.text", RAM, code, 1, 6)])
        segs = [(APP, patched_desc(elf, desc)+bytes(20)), (RAM, code)]
        result = audit.compare(elf, image_bytes(segs), REV, MAXREV)
        self.assertEqual(result["byte_totals"]["mmu_tail_zero_bytes"], 20)
        self.assert_rejected(elf, [(APP, patched_desc(elf, desc)), (RAM, code)], "missing ESP32 flash tail")
        self.assert_rejected(elf, [(APP, patched_desc(elf, desc)+bytes(24)), (RAM, code)], "unexplained")

    def test_changed_section_rechecksum(self):
        elf, segs = ordinary()
        self.assert_rejected(elf, [segs[0], (RAM, b"!"+segs[1][1][1:])], "image/ELF content mismatch")

    def test_nonzero_word_fill(self):
        elf, segs = ordinary()
        self.assert_rejected(elf, [(APP, segs[0][1][:-1]+b"!"), segs[1]], "content mismatch")

    def test_missing_elf_section(self):
        elf, segs = ordinary(extra=[(".dram0.data", 0x3ffb0100, b"data", 1, 3)])
        self.assert_rejected(elf, segs, "coverage incomplete")

    def test_repeated_segment(self):
        elf, segs = ordinary()
        self.assert_rejected(elf, segs+[segs[1]], "overlapping real image segments")

    def test_unexplained_zero_ram(self):
        elf, segs = ordinary()
        self.assert_rejected(elf, [segs[0], (RAM, segs[1][1]+bytes(4))], "unexplained")

    def test_bad_alignment_pad_and_placement(self):
        elf, segs = self.flash_fixture()
        bad = [segs[0], (0, b"!"+segs[1][1][1:]), *segs[2:]]
        self.assert_rejected(elf, bad, "MMU alignment padding")
        bad = [segs[0], (0, segs[1][1][:-4]), *segs[2:]]
        self.assert_rejected(elf, bad, "MMU alignment padding")

    def test_appdesc_digest_absolute_offset_and_field(self):
        elf, segs = ordinary()
        self.assert_rejected(elf, segs[::-1], "image app description placement")
        data = bytearray(segs[0][1]); data[144] ^= 1
        self.assert_rejected(elf, [(APP, bytes(data)), segs[1]], "image app description placement")
        elf, segs = ordinary(field=b"!"+bytes(31))
        self.assert_rejected(elf, segs, "ELF app description digest field")

    def test_unknown_allocated_type_and_nonallocated_selected(self):
        elf, segs = ordinary(extra=[(".note.unmodeled", 0x3ffb2000, b"note", 7, 2)])
        self.assert_rejected(elf, segs, "unsupported allocated ELF section type")
        elf, segs = ordinary(extra=[(".unallocated", 0x3ffb2000, b"data", 1, 0)])
        self.assert_rejected(elf, segs, "nonallocated ELF section selected")

    def test_overlapping_word_padded_sections(self):
        elf, segs = ordinary(extra=[(".late", APP+259, b"data", 1, 2)])
        self.assert_rejected(elf, segs, "ELF selected word-padded address ranges overlap")

    def test_non_file_backed_relation(self):
        elf, segs = ordinary()
        bad = bytearray(elf)
        # Alter the DROM load segment's vaddr while preserving the executable entry.
        struct.pack_into("<I", bad, 52+8, APP+4)
        self.assert_rejected(bytes(bad), segs, "not file-backed by a PT_LOAD")

    def test_canonical_receipt_sha_binding(self):
        elf, segs = ordinary()
        image = image_bytes(segs)
        commit = "a"*40
        tree = "b"*40
        with tempfile.TemporaryDirectory() as path:
            root = Path(path)/"root"; root.mkdir()
            build = Path(path)/"esp32"; build.mkdir()
            cfg = b"synthetic config only"
            inputs = {audit.PROJECT+".elf": elf, audit.PROJECT+".bin": image, "sdkconfig": cfg}
            for name, data in inputs.items():
                (build/name).write_bytes(data)
            receipt = {"sdk_checkout": {"commit": audit.SDK_COMMIT, "tree": audit.SDK_TREE},
                       "sha256": {k:audit.sha(v) for k,v in inputs.items()},
                       "resolved_min_revision": REV, "resolved_max_revision": MAXREV,
                       "image": audit.verify_image(image, "esp32", REV, MAXREV, RAM)}
            raw = json.dumps(receipt).encode(); (build/"qualification_audit.json").write_bytes(raw)
            flat = {"source_tree": tree, "sha256": {"qualification_audit.json": audit.sha(raw)}}
            with patch.object(audit, "audit_dependencies", return_value=flat), \
                 patch.object(audit, "verify_config", return_value=(REV, MAXREV)):
                result = audit.audit(root, build, commit)
                self.assertEqual(result["source_commit"], commit)
                self.assertFalse(result["flash_authorized"])
                self.assertEqual(result["sha256"][audit.PROJECT+".elf"], audit.sha(elf))
                (build/(audit.PROJECT+".bin")).write_bytes(image[:-1]+bytes([image[-1]^1]))
                with self.assertRaisesRegex(audit.Rejected, "image input receipt digest mismatch"):
                    audit.audit(root, build, commit)


if __name__ == "__main__":
    unittest.main()
