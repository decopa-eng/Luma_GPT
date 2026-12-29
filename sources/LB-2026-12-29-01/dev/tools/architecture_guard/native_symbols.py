#!/usr/bin/env python3
"""Read-only symbol/relocation evidence for the two ESP32 qualification TUs.

Checks bounded ELF32 LE Xtensa metadata, not instructions or a call graph.
Consumes only a trusted local build with its canonical structural receipt.
No compiler, linker, external binary, firmware or board is executed.
"""
import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import re
import struct
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audit_qualification import PROJECT, Rejected, read_local, require, sha, strict_json, verify_elf
from native_dependencies import audit as audit_dependencies


ENTRY = "app_main"
PROBE = "_ZN4luma3app13qualification21run_composition_probeEv"
ENTRY_FILE = "qualification_main.cpp"
PROBE_FILE = "qualification_core.cpp"
MAX_ELF = 64 * 1024 * 1024
MAX_OBJECT = 32 * 1024 * 1024
MAX_SECTIONS = 8192
MAX_SYMBOLS = 300_000
MAX_RELOCS = 500_000
ABI_SECTION = ".rodata.luma_qualification_abi"
ABI_SOURCE = "firmware/main/qualification_sdk_abi.inc"
ABI_KEYS = (
    "magic", "schema", "words", "target", "picolibc_major", "picolibc_minor", "picolibc_patch",
    "config_picolibc", "config_newlib_compat", "little_endian", "char_bit", "sizeof_char",
    "sizeof_short", "sizeof_int", "sizeof_long", "sizeof_long_long", "sizeof_void_ptr",
    "sizeof_size_t", "sizeof_ptrdiff_t", "sizeof_intptr_t", "sizeof_uintptr_t", "sizeof_float",
    "sizeof_double", "sizeof_long_double", "alignof_void_ptr", "alignof_uint64_t",
    "alignof_max_align_t", "sizeof_time_t", "time_t_signed", "sizeof_clock_t", "sizeof_off_t",
    "off_t_signed", "sizeof_fpos_t", "sizeof_FILE_ptr", "sizeof_timespec", "alignof_timespec",
    "offsetof_timespec_sec", "offsetof_timespec_nsec", "sizeof_timespec_sec", "sizeof_timespec_nsec",
)
ABI_FIXED = {"magic": 0x4c414249, "schema": 1, "words": 40, "target": 1,
             "picolibc_major": 1, "picolibc_minor": 8, "picolibc_patch": 10,
             "config_picolibc": 1, "little_endian": 1, "char_bit": 8, "sizeof_char": 1,
             "sizeof_short": 2, "sizeof_int": 4, "sizeof_long": 4, "sizeof_long_long": 8,
             "sizeof_void_ptr": 4, "sizeof_size_t": 4, "sizeof_ptrdiff_t": 4,
             "sizeof_intptr_t": 4, "sizeof_uintptr_t": 4}

# Explicit conservative family/name inventory. A PASS means only these
# names were absent from undefined symbols of the two objects. Not a safety
# proof, comprehensive allowlist, transitive SDK/ROM audit or IO analysis.
DENIED_PREFIXES = (
    "gpio_", "rmt_", "i2s_", "ledc_", "dac_", "adc_", "spi_bus_", "spi_device_",
    "uart_", "esp_wifi_", "esp_netif_", "esp_mqtt_", "mqtt_client_", "esp_ota_",
    "esp_partition_", "spi_flash_", "esp_flash_", "esp_efuse_", "nvs_", "esp_vfs_",
    "esp_littlefs_", "esp_spiffs_", "esp_event_", "esp_http_", "httpd_", "esp_tls_",
    "esp_websocket_", "esp_bt_", "esp_ble_", "esp_a2d_", "esp_spp_", "heap_caps_",
    "esp_deep_sleep", "esp_light_sleep", "_Znwm", "_Znwj", "_Znam", "_Znaj",
    "_ZdlPv", "_ZdaPv",
)
DENIED_EXACT = {
    "esp_restart", "malloc", "calloc", "realloc", "free", "aligned_alloc", "memalign",
    "posix_memalign", "_malloc_r", "_calloc_r", "_realloc_r", "_free_r",
    "_memalign_r", "open", "close", "write", "read", "fopen", "fclose", "fwrite",
    "fread", "socket", "connect", "send", "recv", "bind", "listen", "accept",
}


@dataclass(frozen=True)
class Section:
    name: str
    kind: int
    flags: int
    addr: int
    offset: int
    size: int
    link: int
    info: int
    entry_size: int


@dataclass(frozen=True)
class Symbol:
    name: str
    value: int
    size: int
    binding: int
    kind: int
    section: int


@dataclass(frozen=True)
class Relocation:
    section: int
    offset: int
    symbol: int
    kind: int


def bounded_span(raw, off, size, reason):
    require(0 <= off <= len(raw) and 0 <= size <= len(raw) - off, reason)
    return raw[off:off + size]


def name_at(table, off):
    require(0 <= off < len(table), "ELF string offset")
    end = table.find(b"\0", off, min(len(table), off + 4097))
    require(end >= off, "ELF unterminated/long string")
    name = table[off:end].decode("ascii")
    require(not any(ord(ch) < 32 or ord(ch) == 127 for ch in name), "ELF control character")
    return name


class NativeELF:
    def __init__(self, raw, expected_type):
        require(52 <= len(raw) <= MAX_ELF and raw[:7] == b"\x7fELF\x01\x01\x01", "ELF identity")
        (kind, machine, version, entry, phoff, shoff, _flags, ehsize, phsize, phnum,
         shsize, shnum, shstr) = struct.unpack_from("<HHIIIIIHHHHHH", raw, 16)
        require(kind == expected_type and machine == 94 and version == 1 and ehsize == 52,
                "ELF type/machine/header")
        require(shsize == 40 and 0 < shstr < shnum <= MAX_SECTIONS and shoff >= 52 and
                shoff + shsize * shnum <= len(raw), "ELF section table")
        rows = [struct.unpack_from("<10I", raw, shoff + shsize * i) for i in range(shnum)]
        require(rows[0] == (0,) * 10 and rows[shstr][1] == 3, "ELF section zero/name table")
        names = bounded_span(raw, rows[shstr][4], rows[shstr][5], "ELF section name range")
        require(names and names[0] == 0 and names[-1] == 0, "ELF section name table")
        self.sections = []
        for name, stype, flags, addr, off, size, link, info, _align, entsize in rows:
            if stype not in (0, 8):  # NOBITS and NULL are not file-backed.
                require(off <= len(raw) and size <= len(raw) - off, "ELF section range")
            require(addr + size <= 1 << 32, "ELF section address range")
            self.sections.append(Section(name_at(names, name), stype, flags, addr, off,
                                         size, link, info, entsize))
        indices = [i for i, sec in enumerate(self.sections) if sec.kind == 2]  # SHT_SYMTAB
        require(len(indices) == 1, "ELF unique static symbol table")
        self.symtab_index = indices[0]
        symtab = self.sections[self.symtab_index]
        require(symtab.entry_size == 16 and symtab.size % 16 == 0 and
                0 < symtab.size // 16 <= MAX_SYMBOLS and 0 < symtab.link < shnum and
                0 < symtab.info <= symtab.size // 16, "ELF symbol table shape")
        strtab = self.sections[symtab.link]
        require(strtab.kind == 3, "ELF symbol name table")
        strings = bounded_span(raw, strtab.offset, strtab.size, "ELF symbol name range")
        require(strings and strings[0] == 0 and strings[-1] == 0, "ELF symbol name table")
        self.symbols = []
        for i in range(symtab.size // 16):
            name, value, size, info, other, section = struct.unpack_from(
                "<IIIBBH", raw, symtab.offset + 16 * i)
            if i == 0:
                require((name, value, size, info, other, section) == (0,) * 6, "ELF null symbol")
            require(section < shnum or 0xff00 <= section < 0xffff, "ELF symbol section index")
            symbol = Symbol(name_at(strings, name), value, size, info >> 4, info & 15, section)
            require((i < symtab.info) == (symbol.binding == 0), "ELF symbol binding partition")
            self.symbols.append(symbol)
        self.relocations = []
        if expected_type == 1:
            require(phnum == 0, "relocatable ELF program header")
            for sec in self.sections:
                if sec.kind not in (4, 9):  # SHT_RELA/SHT_REL
                    continue
                stride = 12 if sec.kind == 4 else 8
                require(sec.entry_size == stride and sec.size % stride == 0 and
                        sec.link == self.symtab_index and 0 < sec.info < shnum and
                        len(self.relocations) + sec.size // stride <= MAX_RELOCS,
                        "ELF relocation table shape/bound")
                target = self.sections[sec.info]
                for pos in range(sec.offset, sec.offset + sec.size, stride):
                    offset, info = struct.unpack_from("<II", raw, pos)
                    sym, relkind = info >> 8, info & 255
                    require(sym < len(self.symbols) and (relkind == 0 or offset < target.size),
                            "ELF relocation symbol/offset")
                    self.relocations.append(Relocation(sec.info, offset, sym, relkind))
            require(self.relocations, "ELF object has no relocations")
        self.loads = []
        if expected_type == 2:
            verify_elf(raw, "esp32")
            for i in range(phnum):
                ptype, off, vaddr, _, filesz, _, flags, _ = struct.unpack_from(
                    "<8I", raw, phoff + i * phsize)
                if ptype == 1 and flags & 1:
                    self.loads.append((off, vaddr, filesz))

    def function(self, name, linked=False):
        matches = [s for s in self.symbols if s.name == name]
        require(len(matches) == 1, "ELF unique function: " + name)
        sym = matches[0]
        require(sym.binding == 1 and sym.kind == 2 and 0 < sym.section < len(self.sections) and
                sym.size > 0, "ELF external defined function: " + name)
        sec = self.sections[sym.section]
        require(sec.kind == 1 and sec.flags & 6 == 6 and sec.addr <= sym.value and
                sym.value - sec.addr + sym.size <= sec.size, "ELF executable function range: " + name)
        if linked:
            require(any(vaddr <= sym.value and sym.value + sym.size <= vaddr + filesz and
                        off + sym.value - vaddr == sec.offset + sym.value - sec.addr
                        for off, vaddr, filesz in self.loads), "ELF function not within executable load: " + name)
        return sym

    def undefined_names(self):
        names = {s.name for s in self.symbols[1:] if s.section == 0}
        require(all(names), "ELF unnamed undefined symbol")
        return sorted(names)


def read_abi_record(raw, elf, expected):
    """Interpret the pinned compile-time record, never execute it or require link retention."""
    indices = [i for i, sec in enumerate(elf.sections) if sec.name == ABI_SECTION]
    if not expected:
        require(not indices, "unexpected ABI record without probe source")
        return {"state": "NOT RUN (probe source absent)"}
    require(len(indices) == 1, "unique ABI record section")
    index = indices[0]
    sec = elf.sections[index]
    require(sec.kind == 1 and sec.flags & 7 == 2 and sec.size == len(ABI_KEYS) * 4,
            "ABI immutable record section shape")
    require(not any(rel.section == index for rel in elf.relocations), "ABI record contains relocations")
    payload = bounded_span(raw, sec.offset, sec.size, "ABI record file range")
    fields = dict(zip(ABI_KEYS, struct.unpack("<" + "I" * len(ABI_KEYS), payload)))
    require(all(fields[k] == v for k, v in ABI_FIXED.items()), "ABI pinned identity/layout words")
    require(all(fields[k] in (0, 1) for k in ("config_newlib_compat", "time_t_signed", "off_t_signed")),
            "ABI boolean word")
    for key, value in fields.items():
        if key.startswith("sizeof_"):
            require(0 < value <= 1024, "ABI size word")
        if key.startswith("alignof_"):
            require(0 < value <= 1024 and value & (value - 1) == 0, "ABI alignment word")
    require(fields["offsetof_timespec_sec"] + fields["sizeof_timespec_sec"] <= fields["sizeof_timespec"] and
            fields["offsetof_timespec_nsec"] + fields["sizeof_timespec_nsec"] <= fields["sizeof_timespec"],
            "ABI timespec field range")
    return {"state": "OBSERVED (object section only)", "section": ABI_SECTION, "bytes": len(payload),
            "sha256": sha(payload), "fields": fields, "linked_retention": "NOT ATTESTED",
            "newlib_or_runtime_equivalence": "NOT ATTESTED"}


def forbid_undefined(elf):
    names = elf.undefined_names()
    denied = [name for name in names if name in DENIED_EXACT or name.startswith(DENIED_PREFIXES)]
    require(not denied, "restricted direct undefined symbol(s): " + ", ".join(denied))
    return names


def probe_reference(entry, main):
    indices = [i for i, s in enumerate(entry.symbols) if s.name == PROBE]
    require(len(indices) == 1 and entry.symbols[indices[0]].section == 0 and
            entry.symbols[indices[0]].binding == 1, "entry probe undefined symbol")
    # Xtensa longcalls may use an associated literal section. We verify a
    # relocation from the app_main code section to that literal section, then
    # a literal relocation to the external probe. This remains section-level
    # evidence, not disassembly or proof that a call executes.
    literal_indices = {i for i, sec in enumerate(entry.sections) if sec.name == ".literal.app_main"}
    require(len(literal_indices) <= 1, "entry literal section ambiguity")
    sites = []
    for rel in entry.relocations:
        if rel.symbol != indices[0] or not rel.kind:
            continue
        if rel.section in literal_indices:
            require(any(r.kind and r.section == main.section and
                        entry.symbols[r.symbol].section == rel.section for r in entry.relocations),
                    "entry literal probe lacks code relocation")
        elif rel.section != main.section:
            continue  # debug info and metadata do not establish code reference
        sites.append({"section": entry.sections[rel.section].name, "offset": rel.offset,
                      "type": rel.kind})
    require(sites, "entry code/literal relocation to probe missing")
    return sites


def map_owner(map_text, section, sym, object_name, build):
    """Recognize GNU ld input-section map lines and match final ELF range.

    The map may place a long input-section name on a preceding line. Ignore
    discarded/zero ranges and require one explicit matching archive/object.
    """
    owners = (f"esp-idf/main/libmain.a({object_name}.obj)",
              f"{build.as_posix()}/esp-idf/main/libmain.a({object_name}.obj)")
    pattern = re.compile(r"(?m)^[ \t]+" + re.escape(section.name) +
                         r"(?:[ \t]+|[ \t]*\r?\n[ \t]+)(0x[0-9a-fA-F]+)[ \t]+"
                         r"(0x[0-9a-fA-F]+)[ \t]+([^\r\n]+?)[ \t]*$")
    observed = []
    for match in pattern.finditer(map_text):
        addr, size, owner = match.groups()
        addr, size = int(addr, 16), int(size, 16)
        if size and addr <= sym.value and sym.value + sym.size <= addr + size:
            observed.append(owner)
    require(len(observed) == 1 and observed[0] in owners, "map input owner/range: " + object_name)
    return {"input_section": section.name, "object": object_name + ".obj", "linked_size": sym.size}


def check_symbols(main_raw, core_raw, executable_raw, map_raw, build, expect_abi=False):
    main, core, linked = (NativeELF(main_raw, 1), NativeELF(core_raw, 1), NativeELF(executable_raw, 2))
    undefined_main, undefined_core = forbid_undefined(main), forbid_undefined(core)
    entry_sym, probe_sym = main.function(ENTRY), core.function(PROBE)
    require(not any(s.name == ENTRY and s.section for s in core.symbols), "entry also defined in core")
    final_entry, final_probe = linked.function(ENTRY, linked=True), linked.function(PROBE, linked=True)
    sites = probe_reference(main, entry_sym)
    # The canonical map digest is verified by the caller before parsing.
    map_text = map_raw.decode("utf-8")
    owner_main = map_owner(map_text, main.sections[entry_sym.section], final_entry, ENTRY_FILE, build)
    owner_core = map_owner(map_text, core.sections[probe_sym.section], final_probe, PROBE_FILE, build)
    require(not any(sec.name == ABI_SECTION for sec in core.sections), "unexpected ABI record in core object")
    abi = read_abi_record(main_raw, main, expect_abi)
    return {"objects": {ENTRY_FILE: {"undefined_symbols": undefined_main, "definition": ENTRY,
                                       "object_symbol_bytes": entry_sym.size, "map": owner_main},
                        PROBE_FILE: {"undefined_symbols": undefined_core, "definition": PROBE,
                                       "object_symbol_bytes": probe_sym.size, "map": owner_core}},
            "entry_to_probe_section_relocations": sites,
            "abi_object_record": abi,
            "restricted_direct_undefined_inventory": "ABSENT (explicit named families only)"}


def audit(root, build, commit):
    root, build = root.resolve(strict=True), build.resolve(strict=True)
    flat = audit_dependencies(root, build, commit)
    receipt_raw = read_local(build, "qualification_audit.json", 1024 * 1024)
    require(sha(receipt_raw) == flat["sha256"]["qualification_audit.json"], "receipt changed after dependency audit")
    receipt = strict_json(receipt_raw)
    objects = {Path(row["source"]).name: row["object"] for row in flat["translation_units"]}
    require(set(objects) == {ENTRY_FILE, PROBE_FILE}, "native symbol object inventory")
    limits = {objects[ENTRY_FILE]: MAX_OBJECT, objects[PROBE_FILE]: MAX_OBJECT,
              PROJECT + ".elf": MAX_ELF, PROJECT + ".map": MAX_ELF}
    raw = {rel: read_local(build, rel, limit) for rel, limit in limits.items()}
    hashes = {rel: sha(data) for rel, data in raw.items()}
    for rel in (PROJECT + ".elf", PROJECT + ".map"):
        require(hashes[rel] == receipt["sha256"][rel], "linked artifact receipt digest: " + rel)
    abi_present = (root / ABI_SOURCE).exists()
    abi_hashes = flat.get("native_sdk_abi_probe_sha256", {})
    require(isinstance(abi_hashes, dict) and set(abi_hashes) == ({ABI_SOURCE} if abi_present else set()),
            "ABI source dependency inventory mismatch")
    if abi_present:
        require(sha(read_local(root, ABI_SOURCE, 2 * 1024 * 1024)) == abi_hashes[ABI_SOURCE],
                "ABI source dependency digest mismatch")
    facts = check_symbols(raw[objects[ENTRY_FILE]], raw[objects[PROBE_FILE]],
                          raw[PROJECT + ".elf"], raw[PROJECT + ".map"], build, abi_present)
    require(all(sha(read_local(build, rel, limit)) == hashes[rel] for rel, limit in limits.items()) and
            read_local(build, "qualification_audit.json", 1024 * 1024) == receipt_raw and
            audit_dependencies(root, build, commit) == flat, "native symbol audit inputs changed")
    return {"schema": 1, "kind": "native-qualification-symbol-metadata-audit", "target": "esp32",
            "source_commit": commit, "source_tree": flat["source_tree"], "sha256": {**flat["sha256"], **hashes},
            **facts, "machine_call_graph_or_runtime": "NOT ATTESTED", "sdk_transitive_io": "NOT ATTESTED",
            "artifact_authenticity": "NOT ATTESTED", "elf_bin_equivalence": "NOT ATTESTED",
            "product_qualification": "NOT RUN", "physical": "NOT RUN", "flash_authorized": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--source-commit", required=True)
    args = parser.parse_args()
    print(json.dumps(audit(args.root, args.build, args.source_commit), sort_keys=True, indent=2))


if __name__ == "__main__":
    try:
        main()
    except (Rejected, OSError, ValueError, KeyError, TypeError, AttributeError, struct.error) as exc:
        print(f"native symbol audit FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
