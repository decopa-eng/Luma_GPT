#!/usr/bin/env python3
"""Compare same-SDK Newlib and Picolibc non-product compile/link observations.

No installation, download, image execution, flashing or device work. This
observes public type layouts and structural images only, not runtime ABI,
reentrancy, compatibility, comparative resource budgets or a release gate.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
from audit_qualification import (audit, config_values, read_local, require, sha,
                                 strict_json, Rejected)
from build_qualification import CANDIDATE, ROOT, verify_checkout
from run_evidence_batch import run_step

sys.path.insert(0, str(Path(__file__).resolve().parent / "architecture_guard"))
from native_dependencies import (MAX_COMPILE_DB, MAX_LOG, MAX_SOURCE, SOURCES,
                                 SDK_API_PROBE, SDK_ABI_PROBE, first_party_objects,
                                 header_inventory, observe_object, parse_dependencies)
from native_symbols import (ABI_FIXED, ABI_KEYS, ABI_SECTION, MAX_OBJECT, NativeELF,
                            bounded_span, read_abi_record)

NEWLIB_SOURCE = Path("firmware/main/qualification_sdk_abi_newlib.inc")
NEWLIB_SECTION = ".rodata.luma_qualification_newlib_abi"
NEWLIB_KEYS = ABI_KEYS[:4] + ("newlib_major", "newlib_minor", "newlib_patch",
                              "config_newlib", "newlib_profile") + ABI_KEYS[9:]
NEWLIB_FIXED = {k: v for k, v in ABI_FIXED.items()
                if k not in ("magic", "picolibc_major", "picolibc_minor",
                             "picolibc_patch", "config_picolibc")}
NEWLIB_FIXED.update(magic=0x4c4e4249, newlib_major=4, newlib_minor=5,
                    newlib_patch=0, config_newlib=1, newlib_profile=1)
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
PROFILES = ("picolibc", "newlib")


def preflight_newlib(env):
    """Observe installed default headers/archive with the pinned compiler.

    The compiler only preprocesses text and reports one filename; no image
    or target instruction is run. Missing files remain an incomplete profile.
    """
    found = shutil.which("xtensa-esp32-elf-g++", path=env.get("PATH", ""))
    require(found is not None, "Newlib preflight compiler unavailable")
    tools = Path(env.get("IDF_TOOLS_PATH", str(Path.home() / ".espressif"))).expanduser().resolve(strict=True)
    package = (tools / "tools/xtensa-esp-elf/esp-15.2.0_20251204/xtensa-esp-elf").resolve(strict=True)
    compiler = Path(found).resolve(strict=True)
    expected = (package / "bin/xtensa-esp32-elf-g++").resolve(strict=True)
    require(compiler == expected and compiler.is_file() and compiler.is_relative_to(package) and
            0 < compiler.stat().st_size <= 256 * 1024 * 1024, "Newlib preflight compiler package path")
    cp = subprocess.run([str(compiler), "-dM", "-E", "-x", "c++", "-"],
                        input="#include <newlib.h>\n", capture_output=True, text=True,
                        env=env, timeout=60, check=False)
    require(cp.returncode == 0 and len(cp.stdout) <= 1024 * 1024,
            "Newlib header preflight failed: " + cp.stderr[-1000:])
    macros = {}
    for name in ("__NEWLIB__", "__NEWLIB_MINOR__", "__NEWLIB_PATCHLEVEL__", "_NEWLIB_VERSION", "__PICOLIBC__"):
        hits = re.findall(r"(?m)^#define " + re.escape(name) + r"(?:\s+([^\r\n]+))?$", cp.stdout)
        require(len(hits) <= 1, "duplicate libc preflight macro")
        if hits:
            macros[name] = hits[0].strip()
    require(all(macros.get(k) == v for k, v in {"__NEWLIB__": "4", "__NEWLIB_MINOR__": "5",
                "__NEWLIB_PATCHLEVEL__": "0", "_NEWLIB_VERSION": '"4.5.0"'}.items()) and
            "__PICOLIBC__" not in macros, "default compiler Newlib header identity mismatch")
    libc = subprocess.run([str(compiler), "-print-file-name=libc.a"], capture_output=True,
                          text=True, env=env, timeout=60, check=False)
    require(libc.returncode == 0 and len(libc.stdout.splitlines()) == 1,
            "Newlib preflight archive lookup failed")
    found_archive = Path(libc.stdout.strip())
    require(found_archive.is_absolute(), "Newlib default libc.a not found")
    archive = found_archive.resolve(strict=True)
    require(archive.is_file() and archive.is_relative_to(package) and
            8 < archive.stat().st_size <= 256 * 1024 * 1024,
            "Newlib preflight archive not within pinned package")
    with archive.open("rb") as f:
        require(f.read(8) == b"!<arch>\n", "Newlib preflight libc.a archive magic")
        f.seek(0)
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    with compiler.open("rb") as f:
        compiler_hash = hashlib.file_digest(f, "sha256").hexdigest()
    return {"status": "PASS", "compiler_sha256": compiler_hash, "macros": macros,
            "archive_relative": archive.relative_to(package).as_posix(),
            "archive_bytes": archive.stat().st_size, "archive_sha256": digest,
            "actual_link_archive_ownership": "NOT ATTESTED"}


def read_newlib_record(raw, elf):
    indices = [i for i, sec in enumerate(elf.sections) if sec.name == NEWLIB_SECTION]
    require(len(indices) == 1 and not any(sec.name == ABI_SECTION for sec in elf.sections),
            "unique Newlib ABI record section")
    idx = indices[0]
    sec = elf.sections[idx]
    require(sec.kind == 1 and sec.flags & 7 == 2 and sec.size == 160,
            "Newlib immutable ABI record section shape")
    require(not any(rel.section == idx for rel in elf.relocations), "Newlib ABI record contains relocations")
    payload = bounded_span(raw, sec.offset, sec.size, "Newlib ABI record file range")
    fields = dict(zip(NEWLIB_KEYS, struct.unpack("<40I", payload)))
    require(all(fields[k] == v for k, v in NEWLIB_FIXED.items()), "Newlib pinned ABI identity/layout words")
    require(all(fields[k] in (0, 1) for k in ("time_t_signed", "off_t_signed")), "Newlib ABI boolean word")
    for key, value in fields.items():
        if key.startswith("sizeof_"):
            require(0 < value <= 1024, "Newlib ABI size word")
        if key.startswith("alignof_"):
            require(0 < value <= 1024 and value & (value - 1) == 0, "Newlib ABI alignment word")
    require(fields["offsetof_timespec_sec"] + fields["sizeof_timespec_sec"] <= fields["sizeof_timespec"] and
            fields["offsetof_timespec_nsec"] + fields["sizeof_timespec_nsec"] <= fields["sizeof_timespec"],
            "Newlib ABI timespec field range")
    return {"state": "OBSERVED (object section only)", "section": NEWLIB_SECTION,
            "bytes": len(payload), "sha256": sha(payload), "fields": fields,
            "linked_retention": "NOT ATTESTED", "runtime_equivalence": "NOT ATTESTED"}


def observe_profile(root, sdk, build, profile, source_id, sdk_id):
    require(profile in PROFILES and build.name == "esp32" and build.parent.name == profile,
            "isolated libc profile build directory")
    receipt_raw = read_local(build, "qualification_audit.json", 1024 * 1024)
    receipt = strict_json(receipt_raw)
    require(receipt["source_checkout"] == source_id and receipt["sdk_checkout"] == sdk_id and
            receipt.get("libc_profile", "picolibc") == profile, "libc profile receipt identity")
    # Re-read the canonical audited artifacts (Ninja query is read-only), not
    # merely a previously serialized receipt status. The alternate explicitly
    # selects Newlib in structural config and compile-marker verification.
    fresh = audit(build, "esp32", sdk, root, libc=profile)
    require(fresh == {k: v for k, v in receipt.items() if k not in ("source_checkout", "sdk_checkout")},
            "libc profile structural receipt mismatch")
    db = read_local(build, "compile_commands.json", MAX_COMPILE_DB)
    response_hashes = {}
    objects = first_party_objects(db, root, build, response_hashes)
    require(sha(db) == receipt["sha256"]["compile_commands.json"] and
            "toolchain/cxxflags" in response_hashes and
            all(v == receipt["sha256"].get(k) for k, v in response_hashes.items()),
            "libc profile compile database/response binding")
    deps_raw = read_local(build, ".ninja_deps", MAX_LOG)
    records = parse_dependencies(deps_raw)
    inventory, _, _ = header_inventory(root)
    abi_rel = SDK_ABI_PROBE if profile == "picolibc" else NEWLIB_SOURCE
    probes = {root / SDK_API_PROBE, root / abi_rel}
    require(all(p.is_file() and p.resolve(strict=True) == p for p in probes), "libc probe source path")
    # Reuse bounded dependency observations for the ABI probe's actual object
    # provenance. This is not the full canonical direct-edge/symbol report for
    # the alternate; that remains explicitly NOT RUN.
    rows = [observe_object(root, build, records, *objects[name], inventory, probes) for name in SOURCES]
    main = objects["qualification_main.cpp"][0].as_posix()
    core = objects["qualification_core.cpp"][0].as_posix()
    main_raw = read_local(build, main, MAX_OBJECT)
    core_raw = read_local(build, core, MAX_OBJECT)
    main_elf, core_elf = NativeELF(main_raw, 1), NativeELF(core_raw, 1)
    require(not any(sec.name in (ABI_SECTION, NEWLIB_SECTION) for sec in core_elf.sections),
            "unexpected ABI record in core object")
    if profile == "picolibc":
        require(not any(sec.name == NEWLIB_SECTION for sec in main_elf.sections), "mixed libc ABI records")
        abi = read_abi_record(main_raw, main_elf, True)
    else:
        abi = read_newlib_record(main_raw, main_elf)
    probe_hashes = {p.relative_to(root).as_posix(): sha(read_local(root, p.relative_to(root).as_posix(), MAX_SOURCE))
                    for p in sorted(probes)}
    config = read_local(build, "sdkconfig", 1024 * 1024)
    require(sha(config) == receipt["sha256"]["sdkconfig"] and
            read_local(build, ".ninja_deps", MAX_LOG) == deps_raw and
            read_local(build, "compile_commands.json", MAX_COMPILE_DB) == db and
            read_local(build, main, MAX_OBJECT) == main_raw and read_local(build, core, MAX_OBJECT) == core_raw and
            read_local(build, "qualification_audit.json", 1024 * 1024) == receipt_raw and
            rows == [observe_object(root, build, records, *objects[name], inventory, probes) for name in SOURCES] and
            all(sha(read_local(root, p, MAX_SOURCE)) == v for p, v in probe_hashes.items()),
            "libc observation inputs changed")
    return {"libc": profile, "abi_object_record": abi, "receipt_sha256": sha(receipt_raw),
            "object_sha256": {main: sha(main_raw), core: sha(core_raw)}, "probe_source_sha256": probe_hashes,
            "deps_sha256": sha(deps_raw), "dependency_witness": "PASS (ABI compile input only)",
            "canonical_direct_symbol_guards": "NOT RUN in libc comparison",
            "structural_image": receipt["image"], "placement": receipt["placement"],
            "compile": receipt["compile"], "partition_csv_sha256": receipt["partition_csv_sha256"],
            "partitions": receipt["partitions"], "reference_revision_range": [receipt["resolved_min_revision"], receipt["resolved_max_revision"]],
            "config_sha256": sha(config), "config_values": config_values(config)}


def compare_profiles(picolibc, newlib):
    require(picolibc["libc"] == "picolibc" and newlib["libc"] == "newlib", "libc comparison identity")
    for field in ("compile", "partitions", "partition_csv_sha256", "reference_revision_range"):
        require(picolibc[field] == newlib[field], "libc profile comparison mismatch: " + field)
    pf, nf = picolibc["abi_object_record"]["fields"], newlib["abi_object_record"]["fields"]
    keys = ABI_KEYS[9:]  # only same semantic public layout fields; identity not compared
    equal = [k for k in keys if pf[k] == nf[k]]
    differ = {k: {"picolibc": pf[k], "newlib": nf[k]} for k in keys if pf[k] != nf[k]}
    pc, nc = picolibc["config_values"], newlib["config_values"]
    config_diff = {k: {"picolibc": pc.get(k), "newlib": nc.get(k)}
                   for k in sorted(set(pc) | set(nc)) if pc.get(k) != nc.get(k)}
    require(len(config_diff) <= 4096, "libc config discrepancy count")
    return {"state": "OBSERVED", "comparable_layout_fields": len(keys), "equal_layout_fields": equal,
            "different_layout_fields": differ, "actual_config_differences": config_diff,
            "unsigned_qualification_app_delta_newlib_minus_picolibc_bytes": newlib["structural_image"]["bytes"] - picolibc["structural_image"]["bytes"],
            "bootloader_delta_newlib_minus_picolibc_bytes": newlib["placement"]["bootloader_bytes"] - picolibc["placement"]["bootloader_bytes"],
            "runtime_or_binary_abi_equivalence": "NOT ATTESTED", "product_selection": "NOT RUN"}


def profile_build(root, sdk, out, profile, commit, source_id, sdk_id, env):
    base = out / profile
    base.mkdir(exist_ok=False)
    build = base / "esp32"
    cmd = [sys.executable, str(root / "tools/build_qualification.py"), "--target", "esp32",
           "--source-commit", commit, "--output", str(build)]
    if profile == "newlib":
        cmd += ["--libc", "newlib"]
    result = run_step("native", cmd, base, env, 14400)
    if result["status"] == "PASS":
        try:
            result["evidence"] = observe_profile(root, sdk, build, profile, source_id, sdk_id)
            result["status"] = "PASS"
        except (OSError, ValueError, KeyError, TypeError, AttributeError, struct.error, subprocess.SubprocessError) as exc:
            result["status"] = "FAIL"
            result["reason"] = "ABI/structural observation rejected: " + str(exc)
    return result


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source-commit", required=True)
    p.add_argument("--output", required=True, type=Path, help="fresh directory outside source and SDK")
    args = p.parse_args(argv)
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        env = os.environ.copy()
        os.environ["GIT_OPTIONAL_LOCKS"] = env["GIT_OPTIONAL_LOCKS"] = "0"
        env["PYTHONDONTWRITEBYTECODE"] = "1"
        sdk_value = env.get("IDF_PATH")
        require(sdk_value, "activate the existing pinned candidate SDK; IDF_PATH required")
        sdk = Path(sdk_value).resolve(strict=True)
        source_id = verify_checkout(ROOT, args.source_commit)
        sdk_id = verify_checkout(sdk, CANDIDATE)
        require(sdk_id["tree"] == SDK_TREE, "pinned SDK tree mismatch")
        out = args.output
        require(out.is_absolute(), "absolute output required")
        out = out.parent.resolve(strict=True) / out.name
        require(not os.path.lexists(out) and not out.is_relative_to(ROOT) and not out.is_relative_to(sdk),
                "fresh output outside source and SDK required")
        out.mkdir(exist_ok=False)
        try:
            preflight = preflight_newlib(env)
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            preflight = {"status": "INCOMPLETE", "reason": str(exc)}
        profiles = {}
        def run_profile(profile):
            try:
                return profile_build(ROOT, sdk, out, profile, args.source_commit, source_id, sdk_id, env)
            except (OSError, ValueError, TypeError, subprocess.SubprocessError) as exc:
                return {"status": "FAIL", "returncode": None, "reason": str(exc)}
        # Canonical Picolibc remains independent of the alternate profile.
        profiles["picolibc"] = run_profile("picolibc")
        if preflight["status"] == "PASS" and profiles["picolibc"]["status"] != "INTERRUPTED":
            profiles["newlib"] = run_profile("newlib")
        else:
            profiles["newlib"] = {"status": "NOT RUN", "returncode": None, "reason": "preflight incomplete or batch interrupted"}
        checkout_error = None
        try:
            unchanged = (verify_checkout(ROOT, args.source_commit) == source_id and verify_checkout(sdk, CANDIDATE) == sdk_id)
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            unchanged, checkout_error = False, str(exc)
        comparison = {"state": "NOT RUN (one or both profile observations incomplete)"}
        if all(x["status"] == "PASS" for x in profiles.values()):
            try:
                # Bind preflight compiler to the actual Newlib compile receipt.
                require(preflight["compiler_sha256"] in profiles["newlib"]["evidence"]["compile"]["compiler_sha256"].values(),
                        "Newlib preflight compiler not actual compile compiler")
                comparison = compare_profiles(profiles["picolibc"]["evidence"], profiles["newlib"]["evidence"])
            except (ValueError, KeyError, TypeError) as exc:
                comparison = {"state": "FAIL", "reason": str(exc)}
        # Config values are compared above; retain exact config receipt SHA256
        # and differing fields, not redundant complete sdkconfig dictionaries.
        for row in profiles.values():
            if "evidence" in row:
                row["evidence"].pop("config_values", None)
        result = {"schema": 1, "kind": "same-pinned-sdk-libc-compile-observation", "source_checkout": source_id,
                  "sdk_checkout": sdk_id, "checkouts_unchanged": unchanged, "newlib_preflight": preflight,
                  "profiles": profiles, "comparison": comparison,
                  "status": "PASS" if unchanged and comparison["state"] == "OBSERVED" else "FAIL",
                  "runtime_reentrancy": "NOT RUN", "sdk_compatibility": "NOT ATTESTED",
                  "full_toolchain_package_lock": "NOT RUN", "physical": "NOT RUN", "hil": "NOT RUN",
                  "product_qualification": "NOT RUN", "flash_authorized": False}
        if checkout_error is not None:
            result["checkout_error"] = checkout_error
        with (out / "libc_comparison.json").open("x", encoding="utf-8") as f:
            json.dump(result, f, sort_keys=True, indent=2)
            f.write("\n")
        print(json.dumps({"status": result["status"], "output": str(out / "libc_comparison.json")}, sort_keys=True))
        return 0 if result["status"] == "PASS" else 1
    except (OSError, ValueError, KeyError, TypeError, AttributeError, struct.error, subprocess.SubprocessError) as exc:
        print(f"libc comparison rejected: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
