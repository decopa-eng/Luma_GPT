#!/usr/bin/env python3
"""Inert ELF32 byte vectors: no generated fixture is ever executed."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools" / "architecture_guard"))
import native_symbols as a

ENTRY_ADDR = 0x40001000
PROBE_ADDR = ENTRY_ADDR + 16
COMMIT = "1" * 40
TREE = "2" * 40
OBJECTS = {a.ENTRY_FILE: "esp-idf/main/CMakeFiles/__idf_main.dir/qualification_main.cpp.obj",
           a.PROBE_FILE: "esp-idf/main/CMakeFiles/__idf_main.dir/qualification_core.cpp.obj"}


def elf(kind, sections, symbols, relocations=()):
    """Independent numeric ELF bytes with one symtab and optional rela tables.

    Sections: (name, type, flags, address, raw bytes). Symbols: (name,
    value, size, binding/type byte, section). Relocations: (section, offset,
    symbol index, type). Code-looking bytes are deliberately inert zeros.
    """
    rows = [["", 0, 0, 0, b"", 0, 0, 0]]
    rows.extend([*s, 0, 0, 0] for s in sections)
    names = bytearray(b"\0")
    def append_name(value, table):
        if not value:
            return 0
        offset = len(table)
        table.extend(value.encode("ascii") + b"\0")
        return offset
    symdata = bytearray(16)
    first_global = 1
    for name, value, size, info, index in symbols:
        symdata.extend(struct.pack("<IIIBBH", append_name(name, names), value, size, info, 0, index))
        if info >> 4 == 0:
            first_global += 1
    stridx = len(rows)
    rows.append([".strtab", 3, 0, 0, bytes(names), 0, 0, 0])
    symidx = len(rows)
    rows.append([".symtab", 2, 0, 0, bytes(symdata), stridx, first_global, 16])
    by_section = {}
    for section, offset, symindex, reltype in relocations:
        by_section.setdefault(section, []).append(struct.pack("<IIi", offset, symindex << 8 | reltype, 0))
    for section, rels in by_section.items():
        rows.append([".rela" + rows[section][0], 4, 0, 0, b"".join(rels), symidx, section, 12])
    shidx = len(rows)
    rows.append([".shstrtab", 3, 0, 0, b"", 0, 0, 0])
    shnames = bytearray(b"\0")
    offsets = [append_name(row[0], shnames) for row in rows]
    rows[shidx][4] = bytes(shnames)
    header = bytearray(84 if kind == 2 else 52)
    header[:7] = b"\x7fELF\x01\x01\x01"
    data = bytearray(header)
    table = [b"\0" * 40]
    section_offsets = [0]
    for idx, row in enumerate(rows[1:], 1):
        _, stype, flags, addr, raw, link, info, stride = row
        data.extend(b"\0" * ((-len(data)) % 4))
        offset = len(data)
        section_offsets.append(offset)
        data.extend(raw)
        table.append(struct.pack("<10I", offsets[idx], stype, flags, addr, offset, len(raw), link, info, 4, stride))
    data.extend(b"\0" * ((-len(data)) % 4))
    section_table = len(data)
    data.extend(b"".join(table))
    struct.pack_into("<HHIIIIIHHHHHH", data, 16, kind, 94, 1, ENTRY_ADDR if kind == 2 else 0,
                     52 if kind == 2 else 0, section_table, 0, 52, 32 if kind == 2 else 0,
                     1 if kind == 2 else 0, 40, len(rows), shidx)
    if kind == 2:
        struct.pack_into("<8I", data, 52, 1, section_offsets[1], ENTRY_ADDR, ENTRY_ADDR,
                         len(sections[0][4]), len(sections[0][4]), 5, 4)
    return bytes(data)


def main_object(style="literal", forbidden=None, extra_sections=()):
    # Section 1 text, section 2 literal, section 3 non-executable debug.
    sections = [(".text.app_main", 1, 6, 0, bytes(12)), (".literal.app_main", 1, 6, 0, bytes(4)),
                (".debug_info", 1, 0, 0, bytes(4)), *extra_sections]
    syms = [("", 0, 0, 3, 2), (a.ENTRY, 0, 12, 0x12, 1), (a.PROBE, 0, 0, 0x10, 0),
            ("esp_log_write", 0, 0, 0x10, 0)]
    if forbidden:
        syms.append((forbidden, 0, 0, 0x10, 0))
    rels = {"literal": [(1, 0, 1, 20), (2, 0, 3, 1)],
            "direct": [(1, 0, 3, 20)], "orphan": [(2, 0, 3, 1)],
            "debug": [(3, 0, 3, 1)], "zero": [(1, 0, 3, 0)],
            "bad-index": [(1, 0, 255, 20)], "bad-offset": [(1, 12, 3, 20)]}[style]
    return elf(1, sections, syms, rels)


def core_object(forbidden=None, extra_sections=()):
    syms = [(a.PROBE, 0, 12, 0x12, 1), ("memcmp", 0, 0, 0x10, 0)]
    if forbidden:
        syms.append((forbidden, 0, 0, 0x10, 0))
    return elf(1, [(".text." + a.PROBE, 1, 6, 0, bytes(12)), *extra_sections], syms, [(1, 0, 2, 20)])


def executable(*, probe=True, probe_size=12, duplicate=False):
    syms = [(a.ENTRY, ENTRY_ADDR, 12, 0x12, 1)]
    if probe:
        syms.append((a.PROBE, PROBE_ADDR, probe_size, 0x12, 1))
    if duplicate:
        syms.append(syms[0])
    return elf(2, [(".flash.text", 1, 6, ENTRY_ADDR, bytes(32))], syms)


def link_map(build=None):
    prefix = "" if build is None else build.as_posix() + "/"
    return (f" .text.app_main 0x{ENTRY_ADDR:08x} 0xc {prefix}esp-idf/main/libmain.a(qualification_main.cpp.obj)\n"
            f" .text.{a.PROBE}\n"
            f"                0x{PROBE_ADDR:08x} 0xc {prefix}esp-idf/main/libmain.a(qualification_core.cpp.obj)\n").encode()


def abi_vector(*, index=None, value=None, flags=2, truncate=False):
    # Explicit numeric vector, not assembled from production decoder keys.
    words = [0x4c414249, 1, 40, 1, 1, 8, 10, 1, 0, 1, 8, 1, 2, 4, 4, 8,
             4, 4, 4, 4, 4, 4, 8, 8, 4, 8, 8, 8, 1, 4, 8, 1, 8, 4, 16, 8, 0, 8, 8, 4]
    if index is not None:
        words[index] = value
    raw = struct.pack("<40I", *words)
    return (".rodata.luma_qualification_abi", 1, flags, 0, raw[:-4] if truncate else raw)


class SymbolMetadataTests(unittest.TestCase):
    def check(self, main=None, core=None, final=None, mapdata=None, expect_abi=False):
        return a.check_symbols(main if main is not None else main_object(),
                               core if core is not None else core_object(),
                               final if final is not None else executable(),
                               mapdata if mapdata is not None else link_map(), Path("/tmp/esp32"), expect_abi)

    def test_associated_literal_reference(self):
        result = self.check()
        self.assertEqual(result["entry_to_probe_section_relocations"],
                         [{"section": ".literal.app_main", "offset": 0, "type": 1}])
        self.assertEqual(result["objects"][a.ENTRY_FILE]["undefined_symbols"], sorted((a.PROBE, "esp_log_write")))
        self.assertEqual(result["objects"][a.PROBE_FILE]["definition"], a.PROBE)
        self.assertEqual(result["objects"][a.PROBE_FILE]["map"]["linked_size"], 12)

    def test_direct_reference_and_absolute_map_owner(self):
        result = self.check(main=main_object("direct"), mapdata=link_map(Path("/tmp/esp32")))
        self.assertEqual(result["entry_to_probe_section_relocations"][0]["section"], ".text.app_main")

    def test_orphan_literal_rejected(self):
        with self.assertRaisesRegex(a.Rejected, "lacks code relocation"):
            self.check(main=main_object("orphan"))

    def test_debug_only_reference_rejected(self):
        with self.assertRaisesRegex(a.Rejected, "relocation to probe missing"):
            self.check(main=main_object("debug"))

    def test_noop_reference_rejected(self):
        with self.assertRaisesRegex(a.Rejected, "relocation to probe missing"):
            self.check(main=main_object("zero"))

    def test_restricted_direct_reference(self):
        for name in ("gpio_set_level", "rmt_enable", "i2s_channel_enable", "esp_restart", "malloc", "_Znwj"):
            with self.subTest(symbol=name), self.assertRaisesRegex(a.Rejected, "restricted direct undefined"):
                self.check(main=main_object(forbidden=name))
        with self.assertRaisesRegex(a.Rejected, "restricted direct undefined"):
            self.check(core=core_object(forbidden="esp_ota_begin"))

    def test_missing_final_definition(self):
        with self.assertRaisesRegex(a.Rejected, "ELF unique function"):
            self.check(final=executable(probe=False))

    def test_duplicate_final_definition(self):
        with self.assertRaisesRegex(a.Rejected, "ELF unique function"):
            self.check(final=executable(duplicate=True))

    def test_final_definition_outside_executable_section(self):
        with self.assertRaisesRegex(a.Rejected, "ELF executable function range"):
            self.check(final=executable(probe_size=20))

    def test_final_definition_outside_load(self):
        final = bytearray(executable())
        # Leave ELF entry valid, truncate only probe's executable load span.
        struct.pack_into("<II", final, 52 + 16, 12, 12)
        with self.assertRaisesRegex(a.Rejected, "ELF function not within executable load"):
            self.check(final=bytes(final))

    def test_map_owner_missing_or_wrong(self):
        for data in (b"LOAD inert.o\n", link_map().replace(b"qualification_core.cpp.obj", b"other.cpp.obj")):
            with self.subTest(map=data), self.assertRaisesRegex(a.Rejected, "map input owner/range"):
                self.check(mapdata=data)

    def test_map_ambiguous(self):
        with self.assertRaisesRegex(a.Rejected, "map input owner/range"):
            self.check(mapdata=link_map() * 2)

    def test_wrong_machine_and_truncated_section_table(self):
        raw = bytearray(main_object())
        struct.pack_into("<H", raw, 18, 243)
        with self.assertRaisesRegex(a.Rejected, "ELF type/machine"):
            self.check(main=bytes(raw))
        with self.assertRaisesRegex(a.Rejected, "ELF section table"):
            self.check(main=main_object()[:-1])

    def test_invalid_relocation_index_and_range(self):
        for style in ("bad-index", "bad-offset"):
            with self.subTest(style=style), self.assertRaisesRegex(a.Rejected, "ELF relocation symbol/offset"):
                self.check(main=main_object(style))

    def test_abi_record_observations(self):
        result = self.check(main=main_object(extra_sections=[abi_vector()]), expect_abi=True)
        record = result["abi_object_record"]
        self.assertEqual(record["state"], "OBSERVED (object section only)")
        self.assertEqual(record["bytes"], 160)
        self.assertEqual(record["fields"]["picolibc_patch"], 10)
        self.assertEqual(record["fields"]["offsetof_timespec_nsec"], 8)
        self.assertEqual(record["linked_retention"], "NOT ATTESTED")
        self.assertEqual(record["sha256"], hashlib.sha256(abi_vector()[4]).hexdigest())
        self.assertEqual(self.check()["abi_object_record"]["state"], "NOT RUN (probe source absent)")

    def test_abi_record_missing_duplicate_and_unexpected(self):
        with self.assertRaisesRegex(a.Rejected, "unique ABI record section"):
            self.check(expect_abi=True)
        with self.assertRaisesRegex(a.Rejected, "unique ABI record section"):
            self.check(main=main_object(extra_sections=[abi_vector(), abi_vector()]), expect_abi=True)
        with self.assertRaisesRegex(a.Rejected, "unexpected ABI record without probe source"):
            self.check(main=main_object(extra_sections=[abi_vector()]))
        with self.assertRaisesRegex(a.Rejected, "unexpected ABI record in core"):
            self.check(core=core_object(extra_sections=[abi_vector()]))

    def test_abi_record_invalid_content(self):
        cases = [(abi_vector(flags=3), "ABI immutable record section shape"),
                 (abi_vector(truncate=True), "ABI immutable record section shape"),
                 (abi_vector(index=0, value=1), "ABI pinned identity/layout words"),
                 (abi_vector(index=6, value=9), "ABI pinned identity/layout words"),
                 (abi_vector(index=8, value=2), "ABI boolean word"),
                 (abi_vector(index=25, value=3), "ABI alignment word"),
                 (abi_vector(index=27, value=0), "ABI size word"),
                 (abi_vector(index=37, value=16), "ABI timespec field range")]
        for vector, reason in cases:
            with self.subTest(reason=reason), self.assertRaisesRegex(a.Rejected, reason):
                self.check(main=main_object(extra_sections=[vector]), expect_abi=True)

    def test_receipt_binding_and_object_inventory(self):
        with tempfile.TemporaryDirectory(prefix="luma-symbol-vectors-") as name:
            root = Path(name).resolve()
            build = root / "esp32"
            src = root / "source"
            src.mkdir()
            def write(path, data):
                dest = build / path
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(data)
            files = {OBJECTS[a.ENTRY_FILE]: main_object(), OBJECTS[a.PROBE_FILE]: core_object(),
                     a.PROJECT + ".elf": executable(), a.PROJECT + ".map": link_map()}
            for path, raw in files.items():
                write(path, raw)
            receipt = json.dumps({"sha256": {path: hashlib.sha256(raw).hexdigest()
                                            for path, raw in files.items()}}).encode()
            write("qualification_audit.json", receipt)
            flat = {"source_tree": TREE, "sha256": {"qualification_audit.json": hashlib.sha256(receipt).hexdigest()},
                    "translation_units": [{"source": "firmware/main/" + path, "object": obj}
                                          for path, obj in OBJECTS.items()]}
            # Mock only upstream validated dependency receipt, never the ELF parser.
            with patch.object(a, "audit_dependencies", return_value=flat):
                result = a.audit(src, build, COMMIT)
                self.assertEqual(result["source_commit"], COMMIT)
                self.assertEqual(result["source_tree"], TREE)
                self.assertEqual(result["machine_call_graph_or_runtime"], "NOT ATTESTED")
                self.assertFalse(result["flash_authorized"])
                write(a.PROJECT + ".map", b"changed")
                with self.assertRaisesRegex(a.Rejected, "linked artifact receipt digest"):
                    a.audit(src, build, COMMIT)
            with patch.object(a, "audit_dependencies", return_value={**flat, "translation_units": []}):
                with self.assertRaisesRegex(a.Rejected, "native symbol object inventory"):
                    a.audit(src, build, COMMIT)
            # Source presence and exact digest are independently bound to the
            # distinct ABI field in the canonical flat dependency result.
            write(a.PROJECT + ".map", files[a.PROJECT + ".map"])
            write(OBJECTS[a.ENTRY_FILE], main_object(extra_sections=[abi_vector()]))
            probe_source = src / a.ABI_SOURCE
            probe_source.parent.mkdir(parents=True)
            probe_source.write_bytes(b"inert source identity fixture")
            with patch.object(a, "audit_dependencies", return_value=flat):
                with self.assertRaisesRegex(a.Rejected, "ABI source dependency inventory mismatch"):
                    a.audit(src, build, COMMIT)
            abi_flat = {**flat, "native_sdk_abi_probe_sha256": {a.ABI_SOURCE: "0" * 64}}
            with patch.object(a, "audit_dependencies", return_value=abi_flat):
                with self.assertRaisesRegex(a.Rejected, "ABI source dependency digest mismatch"):
                    a.audit(src, build, COMMIT)
            abi_flat["native_sdk_abi_probe_sha256"][a.ABI_SOURCE] = hashlib.sha256(probe_source.read_bytes()).hexdigest()
            with patch.object(a, "audit_dependencies", return_value=abi_flat):
                result = a.audit(src, build, COMMIT)
                self.assertEqual(result["abi_object_record"]["state"], "OBSERVED (object section only)")


if __name__ == "__main__":
    unittest.main()
