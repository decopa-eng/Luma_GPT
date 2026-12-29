#!/usr/bin/env python3
"""Read-only diagnosis of the retained exact EV133 owner repeat build pair.

No rebuild or artifact execution. The historical comparison FAIL and raw byte
differences are immutable. The literal build-root response view and section /
archive member comparisons are diagnostics, not equivalence or release gates.
"""
import argparse
import base64
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
from audit_qualification import PROJECT, read_local, require, sha, strict_json, verify_image
from build_qualification import ROOT, verify_checkout
from run_reproducibility_comparison import (ARTIFACTS, MAX_ARCHIVE, MAX_ALL_ARCHIVES,
                                            MAX_LOG, REPEATS, dig, normalize_db)
sys.path.insert(0, str(ROOT / "tools/architecture_guard"))
from native_image_content import compare as image_coverage, selected_sections, APPDESC

PRIOR_COMMIT = "a24090daabec4ae08a2d6260548430bffed1febc"
PRIOR_TREE = "e47ba0e539581d218b18751376b9682d13ec0f10"
PRIOR_SDK = "051e4c4eb20346e043cdd47bc388fde75ff8af63"
PRIOR_SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
PRIOR_REPORT = "a2a4d4e8ed6bd32a341bd59b81bc3561521860d78e0bf320c7a98a527b87e4de"
REPORT = "reproducibility_comparison.json"
MAX_MEMBERS = 4096
MAX_SECTIONS = 8192
MAX_RESPONSE = 128 * 1024
TOKEN = b"<EXACT_BUILD_ROOT>"


def raw_bound(root, name, limit, expected):
    raw = read_local(root, name, limit, allow_empty=True)
    require(dig(raw) == expected, "EV133 retained digest/length mismatch: " + name)
    return raw


def response_view(raw, build):
    require(len(raw) <= MAX_RESPONSE and TOKEN not in raw and b"\0" not in raw,
            "unsupported response bytes or preexisting diagnostic token")
    prefix = str(build).encode("utf-8")
    require(build.is_absolute(), "absolute build root required")
    pattern = re.compile(re.escape(prefix) + rb"(?=$|[/\s'\"=,])")
    view, replacements = pattern.subn(TOKEN, raw)
    return {"raw": dig(raw), "raw_base64": base64.b64encode(raw).decode("ascii"),
            "diagnostic_sha256": sha(view), "replacements": replacements,
            "normalization": "literal own build root only; no whitespace/time/flag changes"}


def section_records(raw, expected_type):
    """ELF32 little-endian Xtensa section digest inventory; no symbol interpretation."""
    require(52 <= len(raw) <= 64*1024*1024 and raw[:7] == b"\x7fELF\x01\x01\x01",
            "ELF32 file shape")
    kind, machine, version = struct.unpack_from("<HHI", raw, 16)
    shoff, = struct.unpack_from("<I", raw, 32)
    ehsize, _, _, shsize, shnum, shstr = struct.unpack_from("<HHHHHH", raw, 40)
    require(kind == expected_type and machine == 94 and version == 1 and ehsize == 52 and
            shsize == 40 and 0 < shstr < shnum <= MAX_SECTIONS and 52 <= shoff <= len(raw) and
            shnum*40 <= len(raw)-shoff, "ELF section table identity")
    rows = list(struct.iter_unpack("<10I", raw[shoff:shoff+shnum*40]))
    require(rows[0] == (0,)*10 and rows[shstr][1] == 3, "ELF null/name section")
    off, size = rows[shstr][4:6]
    require(off <= len(raw) and size <= len(raw)-off, "ELF string section range")
    names = raw[off:off+size]
    require(names and names[:1] == names[-1:] == b"\0", "ELF name string table")
    records = []
    for index, row in enumerate(rows):
        name, typ, flags, addr, off, size, link, info, alignment, entsize = row
        require(name < len(names) and addr+size <= 1 << 32, "ELF section name/address")
        end = names.find(b"\0", name, min(len(names), name+4097))
        require(end >= name, "ELF section name bound")
        label = names[name:end].decode("ascii")
        require(all(32 <= ord(x) < 127 for x in label), "ELF section name control")
        data_hash = None
        if typ not in (0, 8):
            require(off <= len(raw) and size <= len(raw)-off, "ELF section span")
            data_hash = sha(raw[off:off+size])
        records.append({"index": index, "name": label, "kind": typ, "flags": flags,
                        "address": addr, "file_offset": off, "bytes": size, "link": link,
                        "info": info, "alignment": alignment, "entry_size": entsize,
                        "sha256": data_hash})
    return records


def section_view(records, category):
    # Drop only file_offset here (separate raw file/metadata view retained).
    # Never substitute content or claim instruction/relocation equivalence.
    def selected(row):
        if category == "allocated":
            return bool(row["flags"] & 2)
        if category == "relocation":
            return row["kind"] in (4, 9)
        if category == "debug":
            return row["name"].startswith((".debug_", ".zdebug_"))
        raise ValueError("unknown section category")
    return [{k:v for k,v in row.items() if k != "file_offset"} for row in records if selected(row)]


def archive_members(raw):
    """Bounded regular GNU ar member headers/payload inventory; no extraction."""
    require(raw.startswith(b"!<arch>\n") and len(raw) <= MAX_ARCHIVE, "regular archive magic/bound")
    pos, members = 8, []
    while pos < len(raw):
        require(len(members) < MAX_MEMBERS and len(raw)-pos >= 60, "archive header bound")
        header = raw[pos:pos+60]
        token = header[48:58].strip()
        require(header[58:60] == b"`\n" and token.isdigit(), "archive member header")
        size = int(token)
        pos += 60
        require(size <= len(raw)-pos, "archive member payload span")
        name = header[:16].decode("ascii").rstrip()
        require(name and all(32 <= ord(ch) < 127 for ch in name) and not name.startswith("#1/"),
                "unsupported archive member name")
        members.append((name, sha(header), raw[pos:pos+size]))
        pos += size
        if size & 1:
            require(pos < len(raw) and raw[pos:pos+1] == b"\n", "archive alignment")
            pos += 1
    require(pos == len(raw) and members, "archive complete member inventory")
    return members


def compare_archive(a, b):
    ma, mb = archive_members(a), archive_members(b)
    same_order = [x[0] for x in ma] == [x[0] for x in mb]
    result = {"member_counts": [len(ma), len(mb)], "raw_member_names_in_order_equal": same_order}
    if not same_order:
        result["aligned_member_comparison"] = "NOT RUN (different raw name/order inventory)"
        return result
    counts = {"member_header_different": 0, "member_payload_different": 0,
              "different_xtensa_object_payloads": 0, "object_allocated_section_views_different": 0,
              "object_relocation_section_views_different": 0, "object_debug_section_views_different": 0,
              "other_payloads_different": 0, "unsupported_object_parsing": 0}
    for (name, ha, pa), (_, hb, pb) in zip(ma, mb):
        counts["member_header_different"] += ha != hb
        if pa == pb:
            continue
        counts["member_payload_different"] += 1
        if pa[:7] == pb[:7] == b"\x7fELF\x01\x01\x01":
            try:
                sa, sb = section_records(pa, 1), section_records(pb, 1)
            except (ValueError, UnicodeError, struct.error):
                counts["unsupported_object_parsing"] += 1
                continue
            counts["different_xtensa_object_payloads"] += 1
            for category in ("allocated", "relocation", "debug"):
                counts[f"object_{category}_section_views_different"] += section_view(sa, category) != section_view(sb, category)
        else:
            counts["other_payloads_different"] += 1
    result.update(counts)
    result["aligned_member_comparison"] = "OBSERVED (raw GNU name tokens/order, not resolved symbol semantics)"
    return result


def segment_records(raw, revision, high):
    entry, = struct.unpack_from("<I", raw, 4)
    verify_image(raw, "esp32", revision, high, entry)
    pos, rows = 24, []
    for i in range(raw[1]):
        addr, size = struct.unpack_from("<II", raw, pos)
        pos += 8
        rows.append({"index": i, "address": addr, "offset": pos, "bytes": size,
                     "sha256": sha(raw[pos:pos+size])})
        pos += size
    return {"header_sha256": sha(raw[:24]), "segments": rows,
            "tail_sha256": sha(raw[pos:]), "entry": entry}


def bootloader_segment_records(raw):
    """Bounded read-only format observation, not application revision policy."""
    require(24 <= len(raw) <= 4*1024*1024 and raw[0] == 0xe9 and 1 <= raw[1] <= 16,
            "bootloader image header")
    pos, rows, checksum = 24, [], 0xef
    for i in range(raw[1]):
        require(pos+8 <= len(raw), "bootloader segment header range")
        addr, size = struct.unpack_from("<II", raw, pos)
        pos += 8
        require(size % 4 == 0 and size <= len(raw)-pos and addr+size <= 1 << 32,
                "bootloader segment span")
        contents = raw[pos:pos+size]
        rows.append({"index": i, "address": addr, "offset": pos, "bytes": size, "sha256": sha(contents)})
        for v in contents:
            checksum ^= v
        pos += size
    end = (pos+16)//16*16
    require(end <= len(raw) and raw[pos:end-1] == bytes(end-1-pos) and raw[end-1] == checksum,
            "bootloader image checksum/padding")
    require(raw[23] in (0,1), "bootloader simple hash flag")
    if raw[23]:
        require(end+32 == len(raw) and raw[end:] == bytes.fromhex(sha(raw[:end])), "bootloader simple hash")
    else:
        require(end == len(raw), "bootloader trailing data")
    return {"header_sha256": sha(raw[:24]), "segments": rows, "tail_sha256": sha(raw[pos:]),
            "entry": struct.unpack_from("<I", raw, 4)[0], "image_format": "OBSERVED; not boot policy qualification"}


def app_observation(elf, image, receipt):
    revision, high = receipt["resolved_min_revision"], receipt["resolved_max_revision"]
    coverage = image_coverage(elf, image, revision, high)
    require(coverage["image"] == receipt["image"], "EV133 image receipt mismatch")
    _, sections, _ = selected_sections(elf)
    desc = next(row for row in sections if row.name == APPDESC)
    raw = elf[desc.offset:desc.offset+256]
    # Pinned esp_app_desc.h layout: time[16] offset80, date[16] offset96,
    # app_elf_sha256[32] offset144. Exact bytes, no timestamp normalization.
    require(len(raw) == 256 and raw[144:176] == bytes(32), "app descriptor layout")
    return {"elf_sections": section_records(elf, 2),
            "image_coverage": coverage, "image_segments": segment_records(image, revision, high),
            "appdesc": {"time_hex": raw[80:96].hex(), "date_hex": raw[96:112].hex(),
                        "raw_elf_desc_sha256": sha(raw), "elf_sha256": sha(elf),
                        "image_elf_sha256_insertion": coverage["appdesc_elf_sha256_patch"]["value"]}}


def read_prior_report(root):
    raw = read_local(root, REPORT, 1024*1024)
    require(sha(raw) == PRIOR_REPORT, "exact EV133 owner report SHA256 required")
    report = strict_json(raw)
    source, sdk = report["source_checkout"], report["sdk_checkout"]
    require(source["commit"] == PRIOR_COMMIT and source["tree"] == PRIOR_TREE and
            sdk["commit"] == PRIOR_SDK and sdk["tree"] == PRIOR_SDK_TREE and
            report["kind"] == "canonical-esp32-reproducibility-observation" and
            report["schema"] == 1 and report["status"] == "FAIL" and
            report["checkouts_unchanged"] is True and report["profile"] == "C/Picolibc/-Os" and
            report["flash_authorized"] is False and set(report["builds"]) == set(REPEATS),
            "EV133 identity/scope")
    return report, dig(raw)


def collect(root, report, label):
    row = report["builds"][label]
    require(row["status"] == "PASS" and row["returncode"] == 0, "EV133 repeat not structurally PASS")
    obs = row["evidence"]
    build = root / label / "esp32"
    require(build.resolve(strict=True) == build, "retained build alias")
    receipt_raw = raw_bound(root, f"{label}/esp32/qualification_audit.json", 1024*1024, obs["receipt"])
    receipt = strict_json(receipt_raw)
    require(receipt["source_checkout"] == report["source_checkout"] and
            receipt["sdk_checkout"] == report["sdk_checkout"] and receipt["target"] == "esp32" and
            receipt["flash_authorized"] is False and receipt["product_qualification"] == "NOT RUN" and
            set(receipt["sha256"]) == set(obs["artifacts"]) == set(ARTIFACTS), "EV133 receipt identity/scope")
    for n, meta in obs["logs"].items():
        require(n in ("native.stdout.log", "native.stderr.log"), "unexpected retained log name")
        raw_bound(root, f"{label}/{n}", MAX_LOG, meta)
    data = {}
    for n, limit in ARTIFACTS.items():
        require(receipt["sha256"][n] == obs["artifacts"][n]["sha256"], "EV133 audit/report artifact mismatch")
        data[n] = raw_bound(root, f"{label}/esp32/{n}", limit, obs["artifacts"][n])
    require(normalize_db(data["compile_commands.json"], build) == obs["compile_db_path_view"],
            "EV133 retained path view mismatch")
    view = {n: response_view(data[n], build) for n in ("toolchain/cxxflags", "toolchain/ldflags")}
    # The historical receipt did not hash this generated file. Supplementary
    # observation must not be mistaken for a verified historical input or
    # render all receipt-bound byte diagnostics unavailable when it is missing.
    specs_detail = {"path": "specs/picolibc.specs", "historical_report_digest_bound": False}
    try:
        specs = read_local(build, specs_detail["path"], MAX_RESPONSE)
        specs_detail.update({"status": "OBSERVED", **dig(specs),
                             "raw_base64": base64.b64encode(specs).decode("ascii")})
    except (OSError, ValueError) as exc:
        specs_detail.update({"status": "NOT ATTESTED", "reason": str(exc)})
    app = app_observation(data[PROJECT+".elf"], data[PROJECT+".bin"], receipt)
    boot = data["bootloader/bootloader.bin"]
    # Bootloader image format may differ from application appdesc/revision policy;
    # verify its already audited bytes and report header/segments under its own header.
    boot_segments = None
    try:
        boot_segments = bootloader_segment_records(boot)
    except (ValueError, struct.error) as exc:
        boot_segments = {"status": "NOT ATTESTED", "reason": str(exc), "raw": dig(boot)}
    return {"receipt": dig(receipt_raw), "artifacts": obs["artifacts"], "response_views": view,
            "compile_db_path_view": obs["compile_db_path_view"], "app": app, "bootloader": boot_segments,
            "generated_specs_supplemental": specs_detail}


def supplemental_specs_equal(a, b):
    if a.get("status") != "OBSERVED" or b.get("status") != "OBSERVED":
        return None
    return a["sha256"] == b["sha256"] and a["bytes"] == b["bytes"]


def archive_observations(root, report):
    inventories = [report["builds"][label]["evidence"]["component_archives"] for label in REPEATS]
    require(set(inventories[0]) == set(inventories[1]) and len(inventories[0]) == 44,
            "EV133 exact archive inventory")
    result, totals = {}, [0, 0]
    for n in sorted(inventories[0]):
        require(re.fullmatch(r"esp-idf/[^/]+/lib[^/]+\.a", n) is not None, "unexpected archive path")
        pair = []
        for i, label in enumerate(REPEATS):
            meta = inventories[i][n]
            totals[i] += meta["bytes"]
            require(totals[i] <= MAX_ALL_ARCHIVES, "retained archive total bounds")
            pair.append(raw_bound(root, f"{label}/esp32/{n}", MAX_ARCHIVE, meta))
        result[n] = compare_archive(*pair)
    return {"raw_bytes": totals, "count": len(result), "sha256_and_length_bound": True,
            "member_diagnostics": result}


def output_path(value, previous):
    require(value.is_absolute() and value.suffix == ".json", "absolute fresh JSON output required")
    out = value.parent.resolve(strict=True) / value.name
    require(not os.path.lexists(out) and not out.is_relative_to(previous) and not out.is_relative_to(ROOT),
            "fresh output outside historical and analyzer checkouts")
    return out


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True, help="exact current analyzer checkout, not the prior source")
    parser.add_argument("--previous-output", required=True, type=Path, help="retained EV133 reproducibility directory")
    parser.add_argument("--output", required=True, type=Path, help="fresh JSON output outside both roots")
    args = parser.parse_args(argv)
    try:
        require(sys.platform == "linux", "Linux owner host required")
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        current = verify_checkout(ROOT, args.source_commit)
        previous = args.previous_output
        require(previous.is_absolute() and previous.resolve(strict=True) == previous and previous.is_dir() and
                not previous.is_relative_to(ROOT) and not ROOT.is_relative_to(previous), "prior output boundary")
        out = output_path(args.output, previous)
        report, report_digest = read_prior_report(previous)
        observations = {label: collect(previous, report, label) for label in REPEATS}
        archives = archive_observations(previous, report)
        a, b = (observations[n] for n in REPEATS)
        response_equal = {k: a["response_views"][k]["diagnostic_sha256"] == b["response_views"][k]["diagnostic_sha256"]
                          for k in a["response_views"]}
        sa, sb = a["app"]["elf_sections"], b["app"]["elf_sections"]
        require(verify_checkout(ROOT, args.source_commit) == current and read_prior_report(previous)[1] == report_digest,
                "analyzer checkout or historical report changed")
        result = {"schema": 1, "kind": "ev133-retained-reproducibility-diagnosis-only", "status": "PASS",
                  "status_scope": "historical byte digest rechecks and bounded diagnostics completed, not reproducibility approval",
                  "analyzer_checkout": current, "historical_source_checkout": report["source_checkout"],
                  "historical_sdk_checkout": report["sdk_checkout"], "historical_report": report_digest,
                  "historical_comparison_status": report["status"], "historical_comparison": report["comparison"],
                  "repeats": observations, "direct_archives": archives,
                  "diagnostic_comparison": {"literal_own_root_response_views_equal": response_equal,
                    "generated_specs_raw_equal": supplemental_specs_equal(a["generated_specs_supplemental"], b["generated_specs_supplemental"]),
                    "raw_elf_section_records_equal": sa == sb,
                    **{f"elf_{category}_section_view_equal": section_view(sa, category) == section_view(sb, category)
                       for category in ("allocated", "relocation", "debug")},
                    "appdesc_fields_equal": a["app"]["appdesc"] == b["app"]["appdesc"],
                    "bootloader_segment_view_equal": a["bootloader"] == b["bootloader"]},
                  "historical_raw_output_differences_preserved": True, "full_reproducibility": "NOT ATTESTED",
                  "new_native_build": "NOT RUN", "physical": "NOT RUN", "product_qualification": "NOT RUN",
                  "firmware_execution": "NOT RUN", "flash_authorized": False}
        with out.open("x", encoding="utf-8") as stream:
            json.dump(result, stream, indent=2, sort_keys=True)
            stream.write("\n")
        print(json.dumps({"status": "PASS", "output": str(out),
                          "historical_comparison_status": report["status"],
                          "response_views_equal": response_equal}, sort_keys=True))
        return 0
    except (OSError, ValueError, KeyError, TypeError, UnicodeError, struct.error, subprocess.SubprocessError) as exc:
        print("EV133 retained diagnosis rejected:", exc, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
