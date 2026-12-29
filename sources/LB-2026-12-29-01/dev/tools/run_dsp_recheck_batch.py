#!/usr/bin/env python3
"""Focused owner ANSI DSP retry, optionally observe two clean canonical builds."""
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
from run_evidence_batch import digest, ordinary_file, require, run_step, write_json
from audit_qualification import strict_json
from build_qualification import CANDIDATE, verify_checkout
from qualify_esp_dsp_host import (vendor_identity, pinned_headers, source_observations,
                                  parse_result)

ROOT = Path(__file__).resolve().parents[1]
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
FIXTURES = {
    "fixture_dsp_host": "tests/qualification/test_esp_dsp_host.py",
    "fixture_dsp_recheck": "tests/qualification/test_dsp_recheck_batch.py",
    "fixture_reproducibility": "tests/qualification/test_reproducibility_comparison.py",
}
REQUIRED = ("fixture_dsp_host", "fixture_dsp_recheck", "dsp_host_ansi")
OPTIONAL = ("fixture_reproducibility", "native_reproducibility")
LOG_STEPS = (*FIXTURES, "dsp_host_ansi", "native_reproducibility")
LIMITS = {**dict.fromkeys(FIXTURES, 900), "dsp_host_ansi": 1800, "native_reproducibility": 30000}
DSP_RECEIPT = "esp-dsp-host.json"
REPRO_DIR = "reproducibility"
REPRO_RECEIPT = REPRO_DIR + "/reproducibility_comparison.json"
RECEIPTS = {"dsp_host_ansi": DSP_RECEIPT, "native_reproducibility": REPRO_RECEIPT}
REPRO_EVIDENCE = tuple(REPRO_DIR + "/" + label + "/" + path
                       for label in ("repeat-a", "repeat-b")
                       for path in ("native.stdout.log", "native.stderr.log", "esp32/qualification_audit.json"))
EXCLUDED = {
    "prior_transport_research": "EV132 exact SDK/managed compile-link evidence retained, not replayed",
    "full_host": "full GCC/Clang product regression not selected",
    "optimization_variants": "-O2/LTO variants not selected",
    "esp_dsp_native": "native DSP/AE32 build/execution not selected",
    "network_runtime": "network interoperability not selected",
    "physical": "no board access, provisioning or pin actuation",
    "release": "no release/merge/qualification authorization",
}
MAX_JSON = 8 * 1024 * 1024
MAX_LOG = 64 * 1024 * 1024


def safe_paths(root, dsp, sdk, output):
    roots = [root, dsp] + ([sdk] if sdk is not None else [])
    require(dsp.name == "esp-dsp", "ESP-DSP checkout must be named esp-dsp")
    for i, path in enumerate(roots):
        require(path.is_absolute() and path.is_dir() and path.resolve(strict=True) == path,
                "existing resolved checkout paths required")
        require(all(not path.is_relative_to(other) and not other.is_relative_to(path) for other in roots[:i]),
                "source, DSP and optional SDK must be separate checkouts")
    require(output.is_absolute() and output.suffix.lower() == ".zip", "absolute ZIP output required")
    output = output.parent.resolve(strict=True) / output.name
    require(output.parent.is_dir() and not os.path.lexists(output) and
            all(not output.is_relative_to(path) for path in roots),
            "fresh ZIP output outside all checkouts required")
    return output


def local_json(scratch, name):
    path = scratch / name
    require(ordinary_file(scratch, name) and 0 < path.stat().st_size <= MAX_JSON,
            "missing, aliased or oversized JSON: " + name)
    value = strict_json(path.read_bytes())
    require(isinstance(value, dict), "invalid JSON shape: " + name)
    return value


def bounded_artifact(scratch, name):
    maximum = MAX_JSON if name.endswith(".json") else MAX_LOG
    path = scratch / name
    require(ordinary_file(scratch, name) and path.stat().st_size <= maximum,
            "missing, aliased or oversized evidence: " + name)
    return digest(path)


def check_receipt(row, scratch, source, dsp, headers, first, sdk):
    if row["status"] != "PASS":
        return
    try:
        name = row["name"]
        relative = RECEIPTS[name]
        receipt = local_json(scratch, relative)
        require(type(receipt.get("schema")) is int and receipt["schema"] == 1 and
                receipt.get("status") == "PASS" and receipt.get("source_checkout") == source and
                receipt.get("flash_authorized") is False, "receipt identity/status/scope: " + name)
        if name == "dsp_host_ansi":
            require(receipt.get("kind") == "esp-dsp-host-ansi-numeric-research" and
                    receipt.get("dsp_checkout") == dsp and receipt.get("vendor_headers") == headers and
                    receipt.get("first_party_inputs") == first and
                    receipt.get("actual_backend_execution") == "HOST_ANSI_ONLY" and
                    receipt.get("sanitizers") == ["address", "undefined"] and
                    all(receipt.get(k) == "NOT_RUN" for k in ("physical", "hardware_performance", "ae32_execution",
                        "product_composition", "license_release_approval", "sdk_config_native_abi")) and
                    receipt.get("network_used") is False, "DSP host-only identity and scope")
            parse_result(json.dumps(receipt.get("harness_result"), allow_nan=False))
        else:
            comparison = receipt.get("comparison")
            require(sdk is not None and receipt.get("kind") == "canonical-esp32-reproducibility-observation" and
                    receipt.get("sdk_checkout") == sdk and receipt.get("checkouts_unchanged") is True and
                    all(receipt.get(k) == "NOT RUN" for k in ("physical", "product_qualification", "optimization_variants")) and
                    isinstance(comparison, dict) and comparison.get("state") == "OBSERVED" and
                    comparison.get("same_inputs_observed") is True and comparison.get("full_reproducibility") == "NOT ATTESTED" and
                    comparison.get("byte_reproducibility") in ("SELECTED_BYTES_EQUAL", "SELECTED_BYTES_DIFFER"),
                    "canonical comparison identity and scope")
            builds = receipt.get("builds")
            require(isinstance(builds, dict) and set(builds) == {"repeat-a", "repeat-b"}, "comparison build inventory")
            related = {}
            for label, child in builds.items():
                require(child.get("status") == "PASS" and type(child.get("returncode")) is int and
                        child["returncode"] == 0, "canonical build not PASS: " + label)
                evidence = child["evidence"]
                for path, metadata in (("esp32/qualification_audit.json", evidence["receipt"]),
                                       *((n, evidence["logs"][n]) for n in ("native.stdout.log", "native.stderr.log"))):
                    file_name = REPRO_DIR + "/" + label + "/" + path
                    observed = bounded_artifact(scratch, file_name)
                    require(observed == metadata, "canonical build evidence digest mismatch: " + file_name)
                    related[file_name] = observed
            row["related_evidence"] = related
            # A completed observation and byte-for-byte reproducibility are intentionally different.
            row["byte_reproducibility"] = receipt["comparison"]["byte_reproducibility"]
        row.update({"receipt": relative, **digest(scratch / relative)})
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
        row.update({"status": "FAIL", "reason": str(exc)})


def not_run(name, reason):
    return {"name": name, "status": "NOT RUN", "returncode": None, "reason": reason}


def commands(root, commit, dsp, scratch):
    python = sys.executable
    result = {name: [python, "-B", str(root / path)] for name, path in FIXTURES.items()}
    result["dsp_host_ansi"] = [python, "-B", str(root / "tools/qualify_esp_dsp_host.py"),
        "--source-root", str(root), "--source-commit", commit, "--esp-dsp", str(dsp),
        "--output", str(scratch / DSP_RECEIPT)]
    result["native_reproducibility"] = [python, "-B", str(root / "tools/run_reproducibility_comparison.py"),
        "--source-commit", commit, "--output", str(scratch / REPRO_DIR)]
    return result


def execute_steps(root, source, dsp_path, dsp, headers, first, sdk, scratch, env, runner=run_step):
    command = commands(root, source["commit"], dsp_path, scratch)
    requested = sdk is not None
    steps = {}
    interrupted = False
    for name in ("fixture_dsp_host", "fixture_dsp_recheck", "dsp_host_ansi", *OPTIONAL):
        reason = None
        if interrupted:
            reason = "batch interrupted"
        elif name in OPTIONAL and not requested:
            reason = "optional canonical repeated-build observation not requested"
        elif name == "dsp_host_ansi" and any(steps[n]["status"] != "PASS" for n in REQUIRED[:2]):
            reason = "DSP or batch fixture not passed"
        elif name == "native_reproducibility" and any(steps[n]["status"] != "PASS" for n in
                                                       ("fixture_dsp_recheck", "fixture_reproducibility")):
            reason = "reproducibility or batch fixture not passed"
        if reason:
            steps[name] = not_run(name, reason)
            continue
        print("DSP recheck step:", name, flush=True)
        try:
            row = runner(name, command[name], scratch, env, LIMITS[name])
            require(isinstance(row, dict) and row.get("name") == name and row.get("status") in
                    ("PASS", "FAIL", "TIMEOUT", "INTERRUPTED"), "invalid step result")
            if row["status"] == "PASS":
                require(type(row.get("returncode")) is int and row["returncode"] == 0,
                        "inconsistent passing child status")
            if name in RECEIPTS:
                check_receipt(row, scratch, source, dsp, headers, first, sdk)
        except (OSError, ValueError, TypeError, subprocess.SubprocessError) as exc:
            row = {"name": name, "status": "FAIL", "returncode": None, "reason": str(exc)}
        steps[name] = row
        interrupted = row["status"] == "INTERRUPTED"
        print(f"{name}: {row['status']}", flush=True)
    steps.update({name: not_run(name, reason) for name, reason in EXCLUDED.items()})
    return steps


def batch_passed(steps, unchanged, requested):
    return (unchanged is True and set(steps) == set(LOG_STEPS) | set(EXCLUDED) and
            all(steps[n]["status"] == "PASS" for n in REQUIRED) and
            all(steps[n]["status"] == ("PASS" if requested else "NOT RUN") for n in OPTIONAL) and
            all(steps[n]["status"] == "NOT RUN" for n in EXCLUDED))


def write_evidence(scratch, output, summary):
    """Allowlisted bounded text and receipts only; retain failed step logs too."""
    require(not os.path.lexists(output), "archive output already exists")
    allowlist = (*RECEIPTS.values(), *REPRO_EVIDENCE,
                 *(n + suffix for n in LOG_STEPS for suffix in (".stdout.log", ".stderr.log")))
    observed, rejected = {}, []
    for name in allowlist:
        if not os.path.lexists(scratch / name):
            continue
        try:
            observed[name] = bounded_artifact(scratch, name)
        except (OSError, ValueError):
            rejected.append(name)
    if rejected:
        summary["archive_rejected_artifacts"] = rejected
        summary["status"] = "FAIL"
    for name in LOG_STEPS:
        row = summary["steps"][name]
        if row["status"] == "NOT RUN":
            continue
        expected = [name + ".stdout.log", name + ".stderr.log"]
        if row["status"] == "PASS" and name in RECEIPTS:
            relative = RECEIPTS[name]
            expected.append(relative)
            if observed.get(relative) != {k: row.get(k) for k in ("sha256", "bytes")}:
                summary["status"] = "FAIL"
                summary.setdefault("archive_digest_mismatches", []).append(relative)
            for path, metadata in row.get("related_evidence", {}).items():
                expected.append(path)
                if observed.get(path) != metadata:
                    summary["status"] = "FAIL"
                    summary.setdefault("archive_digest_mismatches", []).append(path)
        missing = [n for n in expected if n not in observed]
        if missing:
            summary["status"] = "FAIL"
            summary.setdefault("archive_missing_artifacts", []).extend(missing)
    summary["included_evidence"] = sorted(observed)
    write_json(scratch / "summary.json", summary)
    observed["summary.json"] = digest(scratch / "summary.json")
    manifest = {"algorithm": "SHA-256", "note": "Manifest itself is not hashed", "files": observed}
    write_json(scratch / "sha256-manifest.json", manifest)
    expected = {**observed, "sha256-manifest.json": digest(scratch / "sha256-manifest.json")}
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in sorted(expected):
            archive.write(scratch / name, name)
    with zipfile.ZipFile(output, "r") as archive:
        require(sorted(archive.namelist()) == sorted(expected), "archive member mismatch")
        for name, metadata in expected.items():
            with archive.open(name) as stream:
                actual = hashlib.file_digest(stream, "sha256").hexdigest()
            require(actual == metadata["sha256"] and archive.getinfo(name).file_size == metadata["bytes"],
                    "archive hash mismatch: " + name)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True, help="exact full clean Luma candidate SHA")
    parser.add_argument("--esp-dsp", required=True, type=Path, help="existing exact ESP-DSP checkout")
    parser.add_argument("--output", required=True, type=Path, help="fresh absolute ZIP")
    parser.add_argument("--reproducibility", action="store_true", help="also compare two clean canonical ESP32 builds; activated candidate SDK required")
    args = parser.parse_args(argv)
    scratch = None
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        require(args.esp_dsp.is_absolute(), "absolute existing ESP-DSP checkout required")
        dsp_path = args.esp_dsp.resolve(strict=True)
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        sdk_path = None
        if args.reproducibility:
            value = os.environ.get("IDF_PATH")
            require(value, "activate existing candidate SDK for optional repeated-build experiment")
            sdk_path = Path(value).resolve(strict=True)
            require((sdk_path / "tools/idf.py").is_file() and (sdk_path / "tools/cmake/project.cmake").is_file(),
                    "missing native SDK files")
        output = safe_paths(ROOT, dsp_path, sdk_path, args.output)
        source, dsp = verify_checkout(ROOT, args.source_commit), vendor_identity(dsp_path)
        headers, first = pinned_headers(dsp_path), source_observations(ROOT)
        sdk = verify_checkout(sdk_path, CANDIDATE) if sdk_path is not None else None
        require(sdk is None or sdk["tree"] == SDK_TREE, "candidate SDK tree mismatch")
        temp = Path("/tmp").resolve(strict=True)
        require(all(not temp.is_relative_to(p) for p in (ROOT, dsp_path, sdk_path) if p is not None),
                "temporary root inside a checkout")
        scratch = Path(tempfile.mkdtemp(prefix="luma-dsp-recheck-", dir=temp)).resolve()
        print("Focused host ANSI retry; optional canonical build comparison. No downloads or board access.", flush=True)
        print("Scratch retained at", scratch, flush=True)
        env = dict(os.environ, PYTHONUNBUFFERED="1", IDF_COMPONENT_MANAGER="0")
        if sdk_path is not None:
            env["IDF_PATH"] = str(sdk_path)
        steps = execute_steps(ROOT, source, dsp_path, dsp, headers, first, sdk, scratch, env)
        summary = {"schema": 1, "kind": "local-dsp-recheck-research-batch-only", "source_checkout": source,
                   "dsp_checkout": dsp, "dsp_headers": headers, "first_party_inputs": first,
                   "sdk_checkout": sdk, "scratch": str(scratch), "steps": steps,
                   "required_steps": list(REQUIRED + (OPTIONAL if args.reproducibility else ())),
                   "reproducibility_requested": args.reproducibility, "status_scope": "selected research steps only",
                   "full_host": "NOT RUN", "native_firmware_execution": "NOT RUN", "network_runtime": "NOT RUN",
                   "physical": "NOT RUN", "hil": "NOT RUN", "product": "NOT RUN", "release": "NOT RUN",
                   "flash_authorized": False,
                   "scope_note": "Host ANSI bounded numeric research only; optional canonical repeated-build observation is not proof of byte equality or product reproducibility. EV132 transport/managed evidence is not replayed."}
        try:
            require(verify_checkout(ROOT, args.source_commit) == source and vendor_identity(dsp_path) == dsp and
                    pinned_headers(dsp_path) == headers and source_observations(ROOT) == first and
                    (sdk_path is None or verify_checkout(sdk_path, CANDIDATE) == sdk), "checkout identity changed during batch")
            summary["checkouts_unchanged"] = True
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            summary["checkouts_unchanged"] = False
            summary["checkout_error"] = str(exc)
        summary["status"] = "PASS" if batch_passed(steps, summary["checkouts_unchanged"], args.reproducibility) else "FAIL"
        write_evidence(scratch, output, summary)
        print(json.dumps({"status": summary["status"], "archive": str(output), "scratch": str(scratch)}, indent=2), flush=True)
        return 0 if summary["status"] == "PASS" else 1
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        print(f"DSP recheck batch rejected: {exc}", file=sys.stderr)
        if scratch is not None:
            print("Scratch retained at", scratch, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
