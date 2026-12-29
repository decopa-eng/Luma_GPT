#!/usr/bin/env python3
"""Observe two clean canonical ESP32 builds without executing target code.

The observation may complete successfully with unequal bytes; this is NOT
reproducibility approval, a controlled optimization result or a release gate.
No downloads, firmware execution, installation, signing or device actions.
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
from audit_qualification import (PROJECT, audit, config_values, read_local,
                                 require, sha, strict_json)
from build_qualification import CANDIDATE, ROOT, verify_checkout
from run_evidence_batch import run_step

SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
REPEATS = ("repeat-a", "repeat-b")
REPORT = "reproducibility_comparison.json"
MAX_LOG = 64 * 1024 * 1024
MAX_ARCHIVE = 128 * 1024 * 1024
MAX_ALL_ARCHIVES = 1024 * 1024 * 1024
MAX_COMPONENTS = 512
TOKEN = "<EXACT_BUILD_ROOT>"
PROFILE_REPRODUCIBLE = "C/Picolibc/-Os/IDF-reproducible"
MAX_RESPONSE = 128 * 1024
ARTIFACTS = {
    "sdkconfig": 1024 * 1024,
    "compile_commands.json": 128 * 1024 * 1024,
    "flasher_args.json": 1024 * 1024,
    PROJECT + ".elf": 64 * 1024 * 1024,
    PROJECT + ".bin": 4 * 1024 * 1024,
    PROJECT + ".map": 64 * 1024 * 1024,
    "bootloader/bootloader.bin": 4 * 1024 * 1024,
    "ota_data_initial.bin": 64 * 1024,
    "partition_table/partition-table.bin": 4096,
    "toolchain/cxxflags": 1024 * 1024,
    "toolchain/ldflags": 1024 * 1024,
}
IMAGE_BYTES = (PROJECT + ".bin", "bootloader/bootloader.bin",
               "ota_data_initial.bin", "partition_table/partition-table.bin")
STRUCTURAL_FIELDS = ("compile", "partitions", "partition_csv_sha256",
                     "resolved_min_revision", "resolved_max_revision",
                     "reference_board_revision_coverage")


def dig(raw):
    return {"sha256": sha(raw), "bytes": len(raw)}


def normalize_db(raw, build):
    """Diagnostic comparison only: JSON structure in original row order.

    Replace literal absolute build root followed by an end-of-string, slash,
    whitespace, quote, equals or comma in string fields. This intentionally
    makes no claim that a differing path embedded in a macro is immaterial
    to program behavior. No warning, flag, row, timestamp or binary byte is
    removed and no raw artifact's digest is changed.
    """
    rows = strict_json(raw)
    require(isinstance(rows, list) and 0 < len(rows) <= 20000, "compile DB rows")
    pattern = re.compile(re.escape(str(build)) + r"(?=$|[/\s'\"=,])")
    count = 0

    def value(v):
        nonlocal count
        require(isinstance(v, str) and TOKEN not in v, "compile DB field or token shape")
        result, matches = pattern.subn(TOKEN, v)
        count += matches
        return result

    normalized = []
    for row in rows:
        require(isinstance(row, dict) and {"directory", "file"} <= set(row) and
                ("command" in row or "arguments" in row), "compile DB row shape")
        nr = {}
        for k, v in row.items():
            require(k in {"file", "directory", "command", "arguments", "output"},
                    "unknown compile DB field")
            if k == "arguments":
                require(isinstance(v, list) and bool(v), "compile DB argv shape")
                nr[k] = [value(a) for a in v]
            else:
                nr[k] = value(v)
        normalized.append(nr)
    canonical = json.dumps(normalized, ensure_ascii=True, separators=(",", ":"), sort_keys=True).encode("ascii")
    return {"sha256": sha(canonical), "rows": len(rows), "replacements": count,
            "normalization": "literal own build path token and JSON key order only; diagnostic, not equivalence"}


def component_inventory(build):
    """Bounded direct <build>/esp-idf/<component>/lib*.a outputs only.

    Does not assert link inclusion, nested SDK archives, tool archives,
    bootloader internally linked libraries or full component package lock.
    """
    root = build / "esp-idf"
    require(root.is_dir() and not root.is_symlink(), "component output root")
    children = sorted(root.iterdir())
    require(len(children) <= MAX_COMPONENTS * 4, "component output directory count")
    archives = {}
    total = 0
    for child in children:
        require(not child.is_symlink(), "component output alias")
        if not child.is_dir():
            continue
        members = sorted(child.glob("lib*.a"))
        require(len(members) <= MAX_COMPONENTS, "component archive count")
        for archive in members:
            require(len(archives) < MAX_COMPONENTS, "component archive count")
            rel = archive.relative_to(build).as_posix()
            raw = read_local(build, rel, MAX_ARCHIVE)
            require(raw.startswith(b"!<arch>\n"), "component archive format: " + rel)
            total += len(raw)
            require(total <= MAX_ALL_ARCHIVES, "component archive bytes bound")
            archives[rel] = dig(raw)
    require("esp-idf/main/libmain.a" in archives and archives, "missing main component archive")
    return archives


def read_receipt(build):
    raw = read_local(build, "qualification_audit.json", 1024 * 1024)
    value = strict_json(raw)
    require(isinstance(value, dict), "structural receipt shape")
    return raw, value


def checked_artifacts(build, hashes):
    require(isinstance(hashes, dict) and set(hashes) == set(ARTIFACTS),
            "canonical receipt artifact inventory mismatch")
    observed, db, config = {}, None, None
    for rel, maximum in ARTIFACTS.items():
        raw = read_local(build, rel, maximum, allow_empty=rel.startswith("toolchain/"))
        observed[rel] = dig(raw)
        require(observed[rel]["sha256"] == hashes[rel], "artifact changed since audit: " + rel)
        if rel == "compile_commands.json":
            db = normalize_db(raw, build)
        elif rel == "sdkconfig":
            config = config_values(raw)
    return observed, db, config


def reproducible_inputs(build, artifacts):
    """Hash-bound raw responses plus exact generated specs, diagnostic path-only view."""
    out = {}
    token = TOKEN.encode("ascii")
    prefix = str(build).encode("utf-8")
    pattern = re.compile(re.escape(prefix) + rb"(?=$|[/\s'\"=,])")
    for rel in ("toolchain/cxxflags", "toolchain/ldflags"):
        raw = read_local(build, rel, MAX_RESPONSE, allow_empty=True)
        require(dig(raw) == artifacts[rel] and token not in raw and b"\0" not in raw,
                "response bytes drift or unsupported diagnostic token: " + rel)
        normalized, count = pattern.subn(token, raw)
        out[rel] = {"raw": dig(raw), "raw_base64": base64.b64encode(raw).decode("ascii"),
                    "path_view_sha256": sha(normalized), "replacements": count}
    raw = read_local(build, "specs/picolibc.specs", MAX_RESPONSE)
    out["specs/picolibc.specs"] = {"raw": dig(raw), "raw_base64": base64.b64encode(raw).decode("ascii")}
    return out


def observe(build, base, sdk, root, source_id, sdk_id, reproducible=False, *, optimization="size"):
    receipt_raw, receipt = read_receipt(build)
    audited = audit(build, "esp32", sdk, root, libc="picolibc", optimization=optimization)
    audited.update(source_checkout=source_id, sdk_checkout=sdk_id)
    require(receipt == audited, "independent structural audit mismatch")
    require(receipt["kind"] == "qualification-output-structural-audit-only" and
            receipt.get("libc_profile", "picolibc") == "picolibc" and
            receipt.get("optimization_profile", "size") == optimization and
            receipt["target"] == "esp32" and receipt["flash_authorized"] is False and
            receipt["product_qualification"] == "NOT RUN", "receipt scope")
    artifacts, db, config = checked_artifacts(build, receipt["sha256"])
    archives = component_inventory(build)
    logs = {n: dig(read_local(base, n, MAX_LOG, allow_empty=True)) for n in
            ("native.stdout.log", "native.stderr.log")}
    if reproducible:
        from build_qualification import verify_reproducible_profile
        profile = verify_reproducible_profile(build, sdk, root, optimization=optimization)
        extra = reproducible_inputs(build, artifacts)
    require(read_receipt(build)[0] == receipt_raw and
            checked_artifacts(build, receipt["sha256"])[0] == artifacts and
            component_inventory(build) == archives, "local outputs changed during observation")
    result = {"receipt": dig(receipt_raw), "logs": logs, "artifacts": artifacts,
            "component_archives": archives, "compile_db_path_view": db,
            "config_values": config,
            "structure": {k: receipt[k] for k in STRUCTURAL_FIELDS},
            "link": receipt["link"], "placement": receipt["placement"],
            "image": receipt["image"]}
    if reproducible:
        require(reproducible_inputs(build, artifacts) == extra and
                verify_reproducible_profile(build, sdk, root, optimization=optimization) == profile,
                "opt-in observed input changed")
        result.update(reproducible_profile=profile, reproducible_inputs=extra)
    return result


def differences(a, b):
    keys = sorted(set(a) | set(b))
    return {k: {"repeat-a": a.get(k), "repeat-b": b.get(k)}
            for k in keys if k not in a or k not in b or a[k] != b[k]}


def compare(a, b, reproducible=False):
    config = differences(a["config_values"], b["config_values"])
    require(len(config) <= 4096, "config difference count")
    structure = differences(a["structure"], b["structure"])
    raw = differences(a["artifacts"], b["artifacts"])
    archives = differences(a["component_archives"], b["component_archives"])
    av, bv = a["compile_db_path_view"], b["compile_db_path_view"]
    diag_equal = av["sha256"] == bv["sha256"] and av["rows"] == bv["rows"]
    response_differences = sorted(n for n in raw if n.startswith("toolchain/"))
    # Byte equality is literal only, independent of the diagnostic path view.
    # Not all native outputs are inventoried; never imply full reproducibility.
    result = {"state": "OBSERVED",
            "same_inputs_observed": not (config or structure or response_differences) and diag_equal,
            "config_value_differences": config, "structural_input_differences": structure,
            "raw_artifact_differences": raw, "component_archive_differences": archives,
            "compile_db_path_view_equal": diag_equal,
            "raw_response_file_differences": response_differences,
            "selected_image_bytes_equal": not any(n in raw for n in IMAGE_BYTES),
            "selected_elf_image_archive_bytes_equal": not (archives or any(n in raw for n in (*IMAGE_BYTES, PROJECT + ".elf"))),
            "byte_reproducibility": "SELECTED_BYTES_EQUAL" if not (raw or archives) else "SELECTED_BYTES_DIFFER",
            "full_reproducibility": "NOT ATTESTED",
            "map_elf_bin_content_authenticity": "NOT ATTESTED",
            "timestamps_normalized": False,
            "scope": "selected audited raw artifacts and direct esp-idf component archives only"}
    if reproducible:
        ra, rb = a["reproducible_inputs"], b["reproducible_inputs"]
        responses = {name: ra[name]["path_view_sha256"] == rb[name]["path_view_sha256"]
                     for name in ("toolchain/cxxflags", "toolchain/ldflags")}
        specs_equal = ra["specs/picolibc.specs"]["raw"] == rb["specs/picolibc.specs"]["raw"]
        pa, pb = a["reproducible_profile"], b["reproducible_profile"]
        profile_equal = pa == pb
        # These observed inputs are not path values. In particular, retain a
        # disagreement in the actual generated config headers or inherited
        # source date epoch rather than treating it as path-only noise.
        stable_profile_fields = ("profile", "resolved_config", "generated_config_headers",
                                 "source_date_epoch", "source_date_epoch_policy")
        stable_inputs_equal = all(pa[k] == pb[k] for k in stable_profile_fields)
        # Profile records may contain effective path-specific flag observations;
        # both are individually verified. Their exact comparison stays diagnostic.
        result.update(response_literal_root_path_views_equal=responses,
                      generated_specs_raw_equal=specs_equal,
                      reproducible_profile_records_equal=profile_equal,
                      reproducible_profile_non_path_inputs_equal=stable_inputs_equal,
                      same_path_normalized_inputs_observed=not (config or structure) and diag_equal and
                          all(responses.values()) and specs_equal and stable_inputs_equal,
                      input_comparison_scope="opt-in only: literal own-root response/DB diagnostic, exact raw generated specs; not byte equivalence")
    return result


def fresh_output(value, root, sdk):
    require(value.is_absolute(), "absolute output required")
    out = value.parent.resolve(strict=True) / value.name
    require(out.parent.is_dir() and not os.path.lexists(out) and
            not out.is_relative_to(root) and not out.is_relative_to(sdk),
            "fresh output outside source and SDK required")
    return out


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source-commit", required=True)
    p.add_argument("--output", type=Path, required=True, help="fresh absolute directory")
    p.add_argument("--reproducible", action="store_true", help="opt-in ESP-IDF reproducible build candidate")
    args = p.parse_args(argv)
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1", IDF_COMPONENT_MANAGER="0",
                   GIT_OPTIONAL_LOCKS="0")
        value = env.get("IDF_PATH")
        require(value, "activate existing candidate SDK; IDF_PATH required")
        sdk = Path(value).resolve(strict=True)
        require(not ROOT.is_relative_to(sdk) and not sdk.is_relative_to(ROOT), "source/SDK boundary")
        env["IDF_PATH"] = str(sdk)
        source_id = verify_checkout(ROOT, args.source_commit)
        sdk_id = verify_checkout(sdk, CANDIDATE)
        require(sdk_id["tree"] == SDK_TREE, "pinned SDK tree mismatch")
        out = fresh_output(args.output, ROOT, sdk)
        out.mkdir(exist_ok=False)
        builds = {}
        for repeat in REPEATS:
            if repeat == REPEATS[1] and builds[REPEATS[0]]["status"] == "INTERRUPTED":
                builds[repeat] = {"status": "NOT RUN", "returncode": None, "reason": "interrupted first build"}
                break
            base = out / repeat
            build = base / "esp32"
            base.mkdir(exist_ok=False)
            command = [sys.executable, "-B", str(ROOT / "tools/build_qualification.py"),
                       "--target", "esp32", "--source-commit", args.source_commit, "--output", str(build)]
            if args.reproducible:
                command.append("--reproducible")
            print("Canonical C/-Os build", repeat, flush=True)
            row = run_step("native", command, base, env, 14400)
            if row["status"] == "PASS":
                try:
                    row["evidence"] = observe(build, base, sdk, ROOT, source_id, sdk_id, args.reproducible)
                except (OSError, ValueError, KeyError, TypeError, AttributeError,
                        struct.error, subprocess.SubprocessError) as exc:
                    row["status"] = "FAIL"
                    row["reason"] = "native repeat observation rejected: " + str(exc)
            builds[repeat] = row
        comparison = {"state": "NOT RUN", "reason": "one or both repeat observations failed"}
        if all(x["status"] == "PASS" for x in builds.values()):
            try:
                comparison = compare(*(builds[n]["evidence"] for n in REPEATS), reproducible=args.reproducible)
            except (OSError, ValueError, KeyError, TypeError) as exc:
                comparison = {"state": "FAIL", "reason": str(exc)}
        for row in builds.values():
            if "evidence" in row:
                row["evidence"].pop("config_values", None)
        checkout_error = None
        try:
            unchanged = (verify_checkout(ROOT, args.source_commit) == source_id and
                         verify_checkout(sdk, CANDIDATE) == sdk_id)
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            unchanged, checkout_error = False, str(exc)
        gate = "same_path_normalized_inputs_observed" if args.reproducible else "same_inputs_observed"
        result = {"schema": 1, "kind": "canonical-esp32-reproducibility-observation",
                  "status": "PASS" if unchanged and comparison.get(gate) is True else "FAIL",
                  "status_scope": "two selected repeat build observations; not byte reproducibility approval",
                  "source_checkout": source_id, "sdk_checkout": sdk_id, "checkouts_unchanged": unchanged,
                  "profile": PROFILE_REPRODUCIBLE if args.reproducible else "C/Picolibc/-Os", "builds": builds, "comparison": comparison,
                  "optimization_variants": "NOT RUN", "full_toolchain_package_lock": "NOT RUN",
                  "physical": "NOT RUN", "hil": "NOT RUN", "product_qualification": "NOT RUN",
                  "flash_authorized": False}
        if checkout_error:
            result["checkout_error"] = checkout_error
        with (out / REPORT).open("x", encoding="utf-8") as f:
            json.dump(result, f, sort_keys=True, indent=2)
            f.write("\n")
        print(json.dumps({"status": result["status"], "output": str(out / REPORT),
                          "byte_reproducibility": comparison.get("byte_reproducibility", "NOT RUN")}, sort_keys=True))
        return 0 if result["status"] == "PASS" else 1
    except (OSError, ValueError, KeyError, TypeError, AttributeError,
            struct.error, subprocess.SubprocessError) as exc:
        print("reproducibility observation rejected:", exc, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
