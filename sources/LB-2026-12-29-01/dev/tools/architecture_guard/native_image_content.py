#!/usr/bin/env python3
"""Read-only unsigned ESP32 qualification application ELF/BIN byte coverage.

Compare file-backed ELF section bytes with image bytes at matching addresses,
including the specified app-description digest insertion. This independently
checks content coverage, not full esptool serialization, signing, bootloader,
execution, flash readiness or authentic origin. No external tool invocation.
Fail closed on unsupported sections, overlaps or unexplained padding.
"""
import argparse
from bisect import bisect_right
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audit_qualification import (PROJECT, MAX_IMAGE, Rejected, read_local,
                                 require, sha, strict_json, verify_elf,
                                 verify_image, verify_config)
from native_dependencies import audit as audit_dependencies


MAX_ELF = 64 * 1024 * 1024
MAX_SECTIONS = 8192
FILE_TYPES = {1, 14, 15, 16}  # PROGBITS, INIT_ARRAY, FINI_ARRAY, PREINIT_ARRAY
FLASH_RANGES = ((0x3f400000, 0x3f800000), (0x400d0000, 0x40400000))
PAGE = 65536
APPDESC = ".flash.appdesc"
DESC_SIZE = 256
DESC_MAGIC = 0xabcd5432
DESC_SHA_OFFSET = 144
IMAGE_SHA_OFFSET = 0xb0
SDK_COMMIT = "051e4c4eb20346e043cdd47bc388fde75ff8af63"
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
# Source-reviewed rules, not evidence that the installed host package exactly
# matches this source. IDF CMake pins -elf-sha256-offset 0xb0 for applications.
RULE_SOURCE = {
    "esptool_version": "5.7.0",
    "esptool_commit": "9873d4ea12a887fdbe9e769b43c5a121401ba3c4",
    "esptool/bin_image.py": "183b65089a9f567479f9a7c8771040e996701c46",
    "esptool/cmds.py": "31514da28d4dae4a13e54b845a2aea2f4aad4704",
    "esptool/targets/esp32.py": "75d095fcc2e3b6ddf3d455bd6a2d0697ccb84478",
    "idf/components/esptool_py/project_include.cmake": "f1037953c617f4e3be4011450e2ed88937ac44d1",
    "idf/components/esp_app_format/include/esp_app_desc.h": "675ab781169241b4408e004cf139dbd7bd969744",
    "idf/components/esp_system/ld/esp32/sections.ld.in": "f420b9ed9c4c6df4d7c0f849faeb0d752a799bb8",
}


def span(raw, offset, size, reason):
    require(0 <= offset <= len(raw) and 0 <= size <= len(raw) - offset, reason)
    return raw[offset:offset + size]


@dataclass(frozen=True)
class Section:
    name: str
    addr: int
    offset: int
    size: int
    expected: bytes

    @property
    def end(self):
        return self.addr + len(self.expected)


def selected_sections(raw):
    """Read bounded esptool section-mode input, refusing unsupported alloc types."""
    require(len(raw) <= MAX_ELF, "ELF size")
    entry = verify_elf(raw, "esp32")
    phoff, shoff = struct.unpack_from("<II", raw, 28)
    phsize, phnum, shsize, shnum, shstr = struct.unpack_from("<HHHHH", raw, 42)
    require(shsize == 40 and 0 < shstr < shnum <= MAX_SECTIONS and shoff >= 52,
            "ELF section table shape")
    table = span(raw, shoff, shsize * shnum, "ELF section table range")
    rows = list(struct.iter_unpack("<10I", table))
    require(rows[0] == (0,) * 10 and rows[shstr][1] == 3, "ELF null/name table")
    strings = span(raw, rows[shstr][4], rows[shstr][5], "ELF section name range")
    require(strings and strings[0] == 0 and strings[-1] == 0, "ELF name table")
    loads = [struct.unpack_from("<8I", raw, phoff + i * phsize) for i in range(phnum)]
    digest = hashlib.sha256(raw).digest()
    sections = []
    omitted_nobits = []
    total = 0
    file_ranges = []
    for name, kind, flags, addr, offset, size, _link, _info, _align, _entsize in rows:
        if kind not in (0, 8):
            require(offset <= len(raw) and size <= len(raw) - offset, "ELF section file range")
        require(addr + size <= 1 << 32, "ELF section address range")
        if not size:
            continue
        require(not flags & 2 or addr != 0, "allocated ELF section at zero address")
        if not addr:
            continue
        require(0 <= name < len(strings), "ELF section name offset")
        end = strings.find(b"\0", name, min(len(strings), name + 4097))
        require(end > name, "ELF section name length")
        secname = strings[name:end].decode("ascii")
        require(all(32 <= ord(x) < 127 for x in secname), "ELF section name characters")
        if kind == 8:
            if flags & 2:
                omitted_nobits.append({"name": secname, "address": addr, "bytes": size})
            continue
        if kind not in FILE_TYPES:
            require(not flags & 2, "unsupported allocated ELF section type")
            continue
        require(flags & 2, "nonallocated ELF section selected by section-mode rules")
        # Verify the ELF file/virtual-address relation, not only arbitrary data
        # at an offset supplied by a section header.
        require(any(p[0] == 1 and p[1] <= offset and offset + size <= p[1] + p[4] and
                    p[2] + offset - p[1] == addr for p in loads),
                "selected ELF section is not file-backed by a PT_LOAD mapping")
        padded = (size + 3) & ~3
        total += padded
        require(total <= MAX_IMAGE and addr + padded <= 1 << 32, "ELF selected byte bound")
        data = span(raw, offset, size, "ELF section data")
        if secname == APPDESC:
            require(kind == 1 and size >= DESC_SIZE and
                    struct.unpack_from("<I", data)[0] == DESC_MAGIC and
                    data[DESC_SHA_OFFSET:DESC_SHA_OFFSET + 32] == bytes(32),
                    "ELF app description digest field/magic")
            data = data[:DESC_SHA_OFFSET] + digest + data[DESC_SHA_OFFSET + 32:]
        sections.append(Section(secname, addr, offset, size, data + bytes(padded-size)))
        file_ranges.append((offset, offset + size))
    require(sections and len({s.name for s in sections}) == len(sections), "ELF selected section names")
    require(sum(s.name == APPDESC for s in sections) == 1, "ELF unique app description")
    file_ranges.sort()
    require(all(a[1] <= b[0] for a, b in zip(file_ranges, file_ranges[1:])),
            "ELF selected file ranges overlap")
    sections.sort(key=lambda s: s.addr)
    require(all(a.end <= b.addr for a, b in zip(sections, sections[1:])),
            "ELF selected word-padded address ranges overlap")
    return entry, sections, omitted_nobits


def flash_range(addr):
    for lo, hi in FLASH_RANGES:
        if lo <= addr < hi:
            return (lo, hi)
    return None


def image_segments(raw, revision, max_revision, entry):
    info = verify_image(raw, "esp32", revision, max_revision, entry)
    pos = 24
    entries = []
    for _ in range(raw[1]):
        addr, size = struct.unpack_from("<II", raw, pos)
        data_offset = pos + 8
        require(size > 0, "zero-length image segment")
        entries.append((addr, data_offset, raw[data_offset:data_offset + size]))
        pos = data_offset + size
    return info, entries


def compare(elf, image, revision, max_revision):
    entry, sections, omitted = selected_sections(elf)
    info, entries = image_segments(image, revision, max_revision, entry)
    addresses = [sec.addr for sec in sections]
    appdesc = next(s for s in sections if s.name == APPDESC)
    require(flash_range(appdesc.addr) == FLASH_RANGES[0] and
            entries[0][0] == appdesc.addr and entries[0][1] == 32 and
            len(entries[0][2]) >= DESC_SIZE and IMAGE_SHA_OFFSET == 32 + DESC_SHA_OFFSET and
            image[IMAGE_SHA_OFFSET:IMAGE_SHA_OFFSET+32] == hashlib.sha256(elf).digest(),
            "image app description placement/ELF digest")
    ranges = sorted((a, a+len(data)) for a, _, data in entries if a)
    require(all(a[1] <= b[0] for a, b in zip(ranges, ranges[1:])), "overlapping real image segments")
    covered = [[] for _ in sections]
    reports = []
    for i, (addr, offset, data) in enumerate(entries):
        end = addr + len(data)
        row = {"index": i, "address": addr, "data_offset": offset, "bytes": len(data),
               "section_bytes": 0, "word_padding_bytes": 0, "mmu_tail_zero_bytes": 0,
               "mmu_alignment_zero_bytes": 0}
        if addr == 0:
            # An address-zero segment in this unsigned section-mode shape is
            # a zero filler for the immediately following flash header/data.
            require(i+1 < len(entries) and flash_range(entries[i+1][0]) is not None and
                    0 < len(data) < PAGE and not any(data) and
                    (offset + len(data) + 8) % PAGE == entries[i+1][0] % PAGE,
                    "unexpected MMU alignment padding")
            row["mmu_alignment_zero_bytes"] = len(data)
            reports.append(row)
            continue
        flash = flash_range(addr)
        if flash:
            require(end <= flash[1] and offset % PAGE == addr % PAGE,
                    "flash image mapping/alignment")
        else:
            require(all(end <= lo or addr >= hi for lo, hi in FLASH_RANGES),
                    "RAM image segment crosses flash mapping")
        cursor = addr
        while cursor < end:
            k = bisect_right(addresses, cursor) - 1
            if k < 0 or cursor >= sections[k].end:
                # Classic ESP32 esptool workaround: zero-fill flash segment
                # tail when it lands fewer than 36 bytes past a 64KiB boundary.
                # Never mask another section or an internal/non-flash gap.
                tail = end - cursor
                remainder = (offset + cursor - addr) % PAGE
                require(flash is not None and cursor > addr and 0 <= remainder < 36 and
                        tail == 36 - remainder and not any(data[cursor-addr:]) and
                        (k+1 == len(sections) or end <= sections[k+1].addr),
                        "unexplained image content or gap")
                row["mmu_tail_zero_bytes"] = tail
                cursor = end
                continue
            sec = sections[k]
            require(flash_range(sec.addr) == flash, "section/image memory region mismatch")
            take = min(sec.end - cursor, end - cursor)
            start_in_sec = cursor - sec.addr
            start_in_img = cursor - addr
            require(data[start_in_img:start_in_img+take] ==
                    sec.expected[start_in_sec:start_in_sec+take],
                    "image/ELF content mismatch: " + sec.name)
            covered[k].append((start_in_sec, start_in_sec+take))
            original = max(0, min(take, sec.size - start_in_sec))
            row["section_bytes"] += original
            row["word_padding_bytes"] += take - original
            cursor += take
        require(row["section_bytes"] > 0, "image segment lacks ELF bytes")
        if flash:
            require((offset+len(data)) % PAGE >= 36, "missing ESP32 flash tail padding")
        reports.append(row)
    for sec, fragments in zip(sections, covered):
        next_offset = 0
        for start, end in sorted(fragments):
            require(start == next_offset and end > start, "ELF coverage gap/duplicate: " + sec.name)
            next_offset = end
        require(next_offset == len(sec.expected), "ELF section coverage incomplete: " + sec.name)
    original_bytes = sum(s.size for s in sections)
    require(sum(r["section_bytes"] for r in reports) == original_bytes, "ELF byte accounting")
    totals = {key: sum(r[key] for r in reports) for key in
              ("section_bytes", "word_padding_bytes", "mmu_tail_zero_bytes", "mmu_alignment_zero_bytes")}
    require(sum(totals.values()) == sum(r["bytes"] for r in reports), "image byte accounting")
    return {"content_coverage": "PASS (selected ELF section-mode bytes at image load addresses)",
            "section_count": len(sections), "selected_sections": [
                {"name": s.name, "address": s.addr, "file_offset": s.offset,
                 "bytes": s.size, "word_padding_bytes": len(s.expected)-s.size,
                 "image_expected_padded_sha256": sha(s.expected)} for s in sections],
            "omitted_allocated_nobits": omitted, "segment_count": len(entries),
            "segments": reports, "byte_totals": totals, "unchanged_elf_section_bytes": original_bytes-32,
            "appdesc_elf_sha256_patch": {"image_offset": IMAGE_SHA_OFFSET,
                                           "section_offset": DESC_SHA_OFFSET, "bytes": 32,
                                           "value": sha(elf), "original_field_zero": True},
            "image": info}


def audit(root, build, commit):
    root, build = root.resolve(strict=True), build.resolve(strict=True)
    flat = audit_dependencies(root, build, commit)
    receipt_raw = read_local(build, "qualification_audit.json", 1024*1024)
    require(sha(receipt_raw) == flat["sha256"]["qualification_audit.json"], "image canonical receipt digest")
    receipt = strict_json(receipt_raw)
    require(receipt["sdk_checkout"]["commit"] == SDK_COMMIT and receipt["sdk_checkout"]["tree"] == SDK_TREE,
            "image receipt SDK candidate")
    limits = {PROJECT+".elf": MAX_ELF, PROJECT+".bin": MAX_IMAGE, "sdkconfig": 1024*1024}
    inputs = {name: read_local(build, name, limit) for name, limit in limits.items()}
    digests = {name: sha(data) for name, data in inputs.items()}
    require(all(receipt["sha256"][name] == digest for name, digest in digests.items()),
            "image input receipt digest mismatch")
    revision, max_revision = verify_config(inputs["sdkconfig"], "esp32")
    require((revision, max_revision) == (receipt["resolved_min_revision"], receipt["resolved_max_revision"]),
            "image resolved revision receipt mismatch")
    evidence = compare(inputs[PROJECT+".elf"], inputs[PROJECT+".bin"], revision, max_revision)
    require(evidence["image"] == receipt["image"], "image structural receipt mismatch")
    require(all(read_local(build, name, limit) == inputs[name] for name, limit in limits.items()) and
            read_local(build, "qualification_audit.json", 1024*1024) == receipt_raw and
            audit_dependencies(root, build, commit) == flat, "image input changed during audit")
    return {"schema": 1, "kind": "native-qualification-section-content-audit", "target": "esp32",
            "source_commit": commit, "source_tree": flat["source_tree"],
            "sdk_commit": SDK_COMMIT, "sdk_tree": SDK_TREE,
            "rule_source": RULE_SOURCE, **evidence, "sha256": {**flat["sha256"], **digests},
            "full_generator_serialization": "NOT ATTESTED", "generator_package_authenticity": "NOT ATTESTED",
            "bootloader_content_equivalence": "NOT RUN", "signed_release_equivalence": "NOT RUN",
            "artifact_authenticity": "NOT ATTESTED", "product_qualification": "NOT RUN",
            "physical": "NOT RUN", "flash_authorized": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--source-commit", required=True)
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.root, args.build, args.source_commit), sort_keys=True, indent=2))
        return 0
    except (Rejected, OSError, ValueError, KeyError, TypeError, AttributeError, struct.error) as exc:
        print(f"native image section-content audit FAIL: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
