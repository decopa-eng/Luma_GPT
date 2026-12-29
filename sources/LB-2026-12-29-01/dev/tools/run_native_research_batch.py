#!/usr/bin/env python3
"""Focused non-product native research: one libc pair, read-only C audits, optional DSP.

All commands are explicit local qualification tools. No SDK/package download or
installation, board access, firmware execution, flash, or full-host regression.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

sys.dont_write_bytecode = True
from run_evidence_batch import (digest, ordinary_file, output_path, require,
                                run_step, write_json)
from audit_qualification import strict_json

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = (
    ("fixture_libc_comparison", "tests/qualification/test_libc_comparison.py"),
    ("fixture_sdk_abi_probe", "tests/qualification/test_sdk_abi_probe.py"),
    ("fixture_native_header_manifest", "tests/qualification/test_native_header_manifest.py"),
    ("fixture_build_boundary", "tests/qualification/test_build_boundary.py"),
    ("fixture_output_audit", "tests/qualification/test_output_audit.py"),
    ("fixture_audit_mutants", "tests/qualification/test_audit_mutants.py"),
    ("fixture_native_runtime_archives", "tests/qualification/test_native_runtime_archives.py"),
    ("fixture_native_image_content", "tests/qualification/test_native_image_content.py"),
    ("fixture_esp_dsp_qualification", "tests/qualification/test_esp_dsp_qualification.py"),
    ("fixture_native_research_batch", "tests/qualification/test_native_research_batch.py"),
)
C_BUILD = "libc/picolibc/esp32"
C_RECEIPT = C_BUILD + "/qualification_audit.json"
NEWLIB_RECEIPT = "libc/newlib/esp32/qualification_audit.json"
LIBC_REPORT = "libc/libc_comparison.json"
DSP_BUILD = "esp-dsp/esp32"
DSP_RECEIPT = DSP_BUILD + "/esp_dsp_qualification.json"
DSP_COMMIT = "a53a0756833c045311ea1d79a2badf495cdfde4c"
DSP_TREE = "f68540c0dfc7b312e8b750b3e1916b7634e6268a"
DSP_TAG = "7a0f3edf86dd530f7a7f42a4b54eb04a0cd57384"
CANONICAL_DEPENDENT = ("native_guard", "native_direct_edges", "native_symbols",
                       "native_runtime_archives", "native_image_content")
REQUIRED = tuple(name for name, _ in FIXTURES) + (
    "libc_comparison", "canonical_picolibc_receipt", *CANONICAL_DEPENDENT,
)
LOG_STEPS = tuple(name for name in REQUIRED if name != "canonical_picolibc_receipt") + ("esp_dsp",)
ARTIFACTS = (LIBC_REPORT, C_RECEIPT, NEWLIB_RECEIPT, DSP_RECEIPT,
             "libc/picolibc/native.stdout.log", "libc/picolibc/native.stderr.log",
             "libc/newlib/native.stdout.log", "libc/newlib/native.stderr.log")
LIMITS = dict.fromkeys((n for n, _ in FIXTURES), 900)
# Two native builds have independent bounds within the comparison tool. Allow
# their combined worst case plus a margin; it handles its own Ctrl-C cleanup.
LIMITS.update({"libc_comparison": 36000, "esp_dsp": 14400})
LIMITS.update(dict.fromkeys(CANONICAL_DEPENDENT, 3600))
MAX_JSON = 4 * 1024 * 1024
MAX_LOG = 64 * 1024 * 1024
BOUNDED_PICOLIBC_FILES = {
    "sdkconfig": 1024 * 1024, "compile_commands.json": 128 * 1024 * 1024,
    "luma_qualification_not_product.elf": 64 * 1024 * 1024,
    "luma_qualification_not_product.bin": 4 * 1024 * 1024,
    "luma_qualification_not_product.map": 64 * 1024 * 1024,
}


def local_json(scratch, relative):
    require(ordinary_file(scratch, relative), "missing or aliased JSON receipt: " + relative)
    path = scratch / relative
    require(0 < path.stat().st_size <= MAX_JSON, "JSON receipt size: " + relative)
    value = strict_json(path.read_bytes())
    require(isinstance(value, dict), "JSON receipt shape: " + relative)
    return value


def comparison_report(scratch, source, sdk):
    report = local_json(scratch, LIBC_REPORT)
    require(report.get("source_checkout") == source and report.get("sdk_checkout") == sdk,
            "libc comparison checkout identity")
    require(isinstance(report.get("profiles"), dict), "libc comparison profile records")
    return report


def canonical_receipt(scratch, source, sdk):
    """Gate C-only audits on a real, independently successful structural build.

    The B build or C ABI observation may fail without invalidating C structural
    receipt eligibility. This verifies input hashes, not an authenticity proof.
    """
    report = comparison_report(scratch, source, sdk)
    profile = report["profiles"].get("picolibc")
    require(isinstance(profile, dict) and type(profile.get("returncode")) is int and
            profile["returncode"] == 0, "C profile structural build not successful")
    receipt = local_json(scratch, C_RECEIPT)
    require(receipt.get("schema") == 1 and receipt.get("kind") == "qualification-output-structural-audit-only" and
            receipt.get("target") == "esp32" and receipt.get("libc_profile", "picolibc") == "picolibc" and
            receipt.get("source_checkout") == source and receipt.get("sdk_checkout") == sdk and
            receipt.get("product_qualification") == "NOT RUN" and
            receipt.get("reference_board_qualification") == "NOT RUN" and
            receipt.get("flash_authorized") is False, "canonical C receipt identity/scope")
    hashes = receipt.get("sha256")
    require(isinstance(hashes, dict), "missing C receipt hashes")
    for name, maximum in BOUNDED_PICOLIBC_FILES.items():
        relative = C_BUILD + "/" + name
        path = scratch / relative
        require(ordinary_file(scratch, relative) and 0 < path.stat().st_size <= maximum,
                "missing, aliased or oversized C artifact: " + name)
        require(digest(path)["sha256"] == hashes.get(name), "C receipt artifact hash mismatch: " + name)
    return {"receipt": C_RECEIPT, **digest(scratch / C_RECEIPT)}


def not_run(name, reason):
    return {"name": name, "status": "NOT RUN", "returncode": None, "reason": reason}


def check_successful_comparison(row, scratch, source, sdk):
    if row["status"] != "PASS":
        return
    try:
        report = comparison_report(scratch, source, sdk)
        profiles = report["profiles"]
        require(report.get("status") == "PASS" and report.get("checkouts_unchanged") is True and
                isinstance(report.get("comparison"), dict) and report["comparison"].get("state") == "OBSERVED",
                "comparison success missing observed B/C result")
        require(all(isinstance(profiles.get(name), dict) and profiles[name].get("status") == "PASS" and
                    type(profiles[name].get("returncode")) is int and profiles[name]["returncode"] == 0
                    for name in ("picolibc", "newlib")), "comparison success missing passing B/C observations")
        receipt = local_json(scratch, NEWLIB_RECEIPT)
        require(receipt.get("kind") == "qualification-output-structural-audit-only" and
                receipt.get("libc_profile") == "newlib" and receipt.get("target") == "esp32" and
                receipt.get("source_checkout") == source and receipt.get("sdk_checkout") == sdk and
                receipt.get("flash_authorized") is False and receipt.get("product_qualification") == "NOT RUN",
                "comparison success missing bound B structural receipt")
    except (OSError, ValueError, KeyError, TypeError) as exc:
        row["status"] = "FAIL"
        row["reason"] = str(exc)


def check_native_report(row, scratch, source):
    if row["status"] != "PASS":
        return
    try:
        value = local_json(scratch, row["name"] + ".stdout.log")
        require(value.get("source_commit") == source["commit"] and value.get("source_tree") == source["tree"] and
                value.get("target") == "esp32" and value.get("flash_authorized") is False,
                "native audit report identity/scope: " + row["name"])
        if row["name"] == "native_runtime_archives":
            require(value.get("status") == "PASS", "runtime archive report status")
        if row["name"] == "native_direct_edges":
            require(value.get("direct_entered_header_edges") == "PASS" and
                    value.get("first_party_flat_closure_match") == "PASS", "native direct report status")
        if row["name"] == "native_image_content":
            require(value.get("content_coverage") == "PASS (selected ELF section-mode bytes at image load addresses)",
                    "native image report status")
    except (OSError, ValueError, KeyError, TypeError) as exc:
        row["status"] = "FAIL"
        row["reason"] = str(exc)


def check_dsp_report(row, scratch, source, sdk):
    if row["status"] != "PASS":
        return
    try:
        value = local_json(scratch, DSP_RECEIPT)
        vendor = value.get("dsp_checkout")
        require(value.get("schema") == 1 and value.get("kind") == "esp-dsp-qualification-compile-link-only" and
                value.get("status") == "PASS" and value.get("target") == "esp32" and
                value.get("source_checkout") == source and value.get("sdk_checkout") == sdk and
                isinstance(vendor, dict) and vendor.get("commit") == DSP_COMMIT and vendor.get("tree") == DSP_TREE and
                vendor.get("upstream_annotated_tag_object") == DSP_TAG and
                value.get("managed_component_manager") == "disabled" and
                value.get("actual_backend_execution") == value.get("physical") == "NOT RUN" and
                value.get("flash_authorized") is False, "DSP receipt identity/scope")
    except (OSError, ValueError, KeyError, TypeError) as exc:
        row["status"] = "FAIL"
        row["reason"] = str(exc)


def commands(root, sdk_path, commit, scratch, esp_dsp):
    python = sys.executable
    tools = root / "tools"
    value = {name: [python, "-B", str(root / path)] for name, path in FIXTURES}
    value["libc_comparison"] = [python, str(tools / "run_libc_comparison.py"),
                                "--source-commit", commit, "--output", str(scratch / "libc")]
    build = scratch / C_BUILD
    common = ["--root", str(root), "--build", str(build), "--source-commit", commit]
    value.update({
        "native_guard": [python, str(tools / "architecture_guard/native_dependencies.py"), *common],
        "native_direct_edges": [python, str(tools / "architecture_guard/native_direct_edges.py"), *common,
                                "--sdk", str(sdk_path), "--native-log", str(build.parent / "native.stdout.log"),
                                "--native-stderr", str(build.parent / "native.stderr.log")],
        "native_symbols": [python, str(tools / "architecture_guard/native_symbols.py"), *common],
        "native_runtime_archives": [python, str(tools / "architecture_guard/native_runtime_archives.py"), *common,
                                    "--sdk", str(sdk_path)],
        "native_image_content": [python, str(tools / "architecture_guard/native_image_content.py"), *common],
    })
    if esp_dsp is not None:
        value["esp_dsp"] = [python, str(tools / "qualify_esp_dsp.py"), "--source-commit", commit,
                            "--esp-dsp", str(esp_dsp), "--output", str(scratch / DSP_BUILD)]
    return value


def execute_steps(root, sdk_path, source, sdk, scratch, env, esp_dsp=None, runner=run_step):
    cmd = commands(root, sdk_path, source["commit"], scratch, esp_dsp)
    steps = {}
    interrupted = False
    for name in (*REQUIRED, "esp_dsp"):
        reason = ("batch interrupted" if interrupted else
                  "canonical C structural receipt not verified" if name in CANONICAL_DEPENDENT and
                  steps["canonical_picolibc_receipt"]["status"] != "PASS" else
                  "optional exact local ESP-DSP checkout not requested" if name == "esp_dsp" and esp_dsp is None else None)
        if reason is not None:
            steps[name] = not_run(name, reason)
            continue
        print("Research step:", name, flush=True)
        if name == "canonical_picolibc_receipt":
            try:
                row = {"name": name, "status": "PASS", **canonical_receipt(scratch, source, sdk)}
            except (OSError, ValueError, KeyError, TypeError) as exc:
                row = {"name": name, "status": "FAIL", "reason": str(exc)}
            row["returncode"] = None  # local validation, not a child process
        else:
            try:
                if name == "esp_dsp":
                    (scratch / DSP_BUILD).parent.mkdir(exist_ok=False)
                row = runner(name, cmd[name], scratch, env, LIMITS[name])
            except (OSError, ValueError, subprocess.SubprocessError) as exc:
                row = {"name": name, "status": "FAIL", "returncode": None, "reason": str(exc)}
            if name == "libc_comparison":
                check_successful_comparison(row, scratch, source, sdk)
            elif name in CANONICAL_DEPENDENT:
                check_native_report(row, scratch, source)
            elif name == "esp_dsp":
                check_dsp_report(row, scratch, source, sdk)
        steps[name] = row
        interrupted = row["status"] == "INTERRUPTED"
        print(f"{name}: {row['status']}", flush=True)
    steps["host"] = not_run("host", "full GCC/Clang regression not selected")
    steps["alternate_newlib_native_guards"] = not_run("alternate_newlib_native_guards",
                                                    "C-only provenance/direct and symbol/image audits")
    return steps


def batch_passed(steps, checkouts_unchanged, dsp_requested):
    expected = set(REQUIRED) | {"esp_dsp", "host", "alternate_newlib_native_guards"}
    return (checkouts_unchanged is True and set(steps) == expected and
            all(steps[name]["status"] == "PASS" for name in REQUIRED) and
            steps["esp_dsp"]["status"] == ("PASS" if dsp_requested else "NOT RUN") and
            steps["host"]["status"] == steps["alternate_newlib_native_guards"]["status"] == "NOT RUN")


def write_evidence(scratch, output, summary):
    """Archive explicit evidence files only; no globbed build tree or raw binaries."""
    require(not os.path.lexists(output), "archive output already exists")
    exact = (*ARTIFACTS, *(name + suffix for name in LOG_STEPS for suffix in (".stdout.log", ".stderr.log")))
    names = []
    rejected = []
    for relative in exact:
        path = scratch / relative
        if not os.path.lexists(path):
            continue
        maximum = MAX_JSON if relative.endswith(".json") else MAX_LOG
        if not ordinary_file(scratch, relative) or path.stat().st_size > maximum:
            rejected.append(relative)
        else:
            names.append(relative)
    if rejected:
        summary["archive_rejected_artifacts"] = rejected
        summary["status"] = "FAIL"
    summary["included_evidence"] = names.copy()
    write_json(scratch / "summary.json", summary)
    names.append("summary.json")
    manifest = {"algorithm": "SHA-256", "note": "Manifest itself is not hashed",
                "files": {name: digest(scratch / name) for name in sorted(names)}}
    write_json(scratch / "sha256-manifest.json", manifest)
    expected = {**manifest["files"], "sha256-manifest.json": digest(scratch / "sha256-manifest.json")}
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in sorted(expected):
            archive.write(scratch / name, name)
    with zipfile.ZipFile(output, "r") as archive:
        require(sorted(archive.namelist()) == sorted(expected), "archive members mismatch")
        for name, metadata in expected.items():
            with archive.open(name) as stream:  # EOF also verifies ZIP CRC
                actual = hashlib.file_digest(stream, "sha256").hexdigest()
            require(actual == metadata["sha256"] and archive.getinfo(name).file_size == metadata["bytes"],
                    "archived evidence digest mismatch: " + name)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", type=Path, required=True, help="new absolute ZIP path")
    parser.add_argument("--esp-dsp", type=Path, help="optional exact existing local ESP-DSP checkout")
    args = parser.parse_args(argv)
    scratch = None
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        from build_qualification import CANDIDATE, verify_checkout
        value = os.environ.get("IDF_PATH")
        require(value, "activate existing candidate SDK; IDF_PATH required")
        sdk_path = Path(value).resolve(strict=True)
        require((sdk_path / "tools/idf.py").is_file() and (sdk_path / "tools/cmake/project.cmake").is_file(),
                "missing native SDK files")
        output = output_path(args.output, ROOT, sdk_path)
        dsp = args.esp_dsp
        if dsp is not None:
            require(dsp.is_absolute(), "ESP-DSP source path must be absolute")
            dsp = dsp.resolve()
            require(not output.is_relative_to(dsp), "output must be outside DSP checkout")
        source = verify_checkout(ROOT, args.source_commit)
        sdk = verify_checkout(sdk_path, CANDIDATE)
        temp = Path("/tmp").resolve(strict=True)
        require(not temp.is_relative_to(ROOT) and not temp.is_relative_to(sdk_path) and
                (dsp is None or not temp.is_relative_to(dsp)), "temporary root inside a source checkout")
        scratch = Path(tempfile.mkdtemp(prefix="luma-native-research-", dir=temp)).resolve()
        print("Native qualification research only: no product, board I/O, execution, installation or flash.", flush=True)
        print("Scratch retained at", scratch, flush=True)
        env = dict(os.environ, IDF_PATH=str(sdk_path), PYTHONUNBUFFERED="1", IDF_COMPONENT_MANAGER="0")
        steps = execute_steps(ROOT, sdk_path, source, sdk, scratch, env, dsp)
        summary = {"schema": 1, "kind": "local-native-qualification-research-batch-only",
                   "source_checkout": source, "sdk_checkout": sdk, "scratch": str(scratch),
                   "steps": steps, "esp_dsp_requested": dsp is not None,
                   "required_steps": list(REQUIRED) + (["esp_dsp"] if dsp is not None else []),
                   "status_scope": "selected focused research steps only", "full_host": "NOT RUN",
                   "physical": "NOT RUN", "hil": "NOT RUN", "product": "NOT RUN", "release": "NOT RUN",
                   "flash_authorized": False, "scope_note": "One B/C build pair; dependent archive/edge/symbol/image audits are C-only. No full-host or runtime equivalence claim."}
        try:
            require(verify_checkout(ROOT, args.source_commit) == source and verify_checkout(sdk_path, CANDIDATE) == sdk,
                    "checkout identity changed during batch")
            summary["checkouts_unchanged"] = True
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            summary["checkouts_unchanged"] = False
            summary["checkout_error"] = str(exc)
        summary["status"] = "PASS" if batch_passed(steps, summary["checkouts_unchanged"], dsp is not None) else "FAIL"
        write_evidence(scratch, output, summary)
        print(json.dumps({"status": summary["status"], "full_host": "NOT RUN", "archive": str(output),
                          "scratch": str(scratch)}, indent=2), flush=True)
        return 0 if summary["status"] == "PASS" else 1
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        print(f"research batch rejected: {exc}", file=sys.stderr)
        if scratch is not None:
            print("Scratch retained at", scratch, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
