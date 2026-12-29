#!/usr/bin/env python3
"""Independent owner DSP spectral parity and opt-in optimization observations (no product execution)."""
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
from qualify_esp_dsp_host import vendor_identity, pinned_headers

ROOT = Path(__file__).resolve().parents[1]
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
FIXTURES = {
    "fixture_research_batch": "tests/qualification/test_dsp_optimization_research_batch.py",
    "fixture_spectral": "tests/qualification/test_esp_dsp_spectral.py",
    "fixture_optimization": "tests/qualification/test_optimization_comparison.py",
    "fixture_profile_build": "tests/qualification/test_reproducible_profile.py",
    "fixture_build_boundary": "tests/qualification/test_build_boundary.py",
}
REQUIRED = ("fixture_research_batch",)
DSP = ("fixture_spectral", "dsp_spectral")
OPT = ("fixture_optimization", "fixture_profile_build", "fixture_build_boundary", "optimization")
LOG_STEPS = REQUIRED + DSP + OPT
LIMITS = {**dict.fromkeys(FIXTURES, 900), "dsp_spectral": 1800, "optimization": 30000}
DSP_RECEIPT = "esp-dsp-spectral.json"
OPT_DIR = "optimization"
OPT_RECEIPT = OPT_DIR + "/optimization_comparison.json"
RECEIPTS = {"dsp_spectral": DSP_RECEIPT, "optimization": OPT_RECEIPT}
OPT_EVIDENCE = tuple(OPT_DIR + "/" + label + "/" + file
                     for label in ("size", "performance")
                     for file in ("native.stdout.log", "native.stderr.log", "esp32/qualification_audit.json"))
EXCLUDED = {
    "prior_transport_research": "EV132 exact SDK/managed compile-link evidence retained, not replayed",
    "prior_ansi_numeric": "EV133 bounded ANSI complex numeric evidence retained, not replayed",
    "prior_reproducibility": "EV134 selected bytes evidence retained, not replayed",
    "full_host": "full GCC/Clang product regression not selected",
    "esp_dsp_native": "native DSP/AE32 build or execution not selected",
    "LTO": "no supported pinned SDK LTO option established; no invented flags",
    "network_runtime": "network interoperability not selected",
    "physical": "no board access, provisioning or pin actuation",
    "release": "no release/merge/qualification authorization",
}
MAX_JSON = 32 * 1024 * 1024
MAX_LOG = 64 * 1024 * 1024


def separate(a, b):
    return not a.is_relative_to(b) and not b.is_relative_to(a)


def safe_paths(root, dsp, sdk, output):
    roots = [root] + [p for p in (dsp, sdk) if p is not None]
    for i, path in enumerate(roots):
        require(path.is_absolute() and path.resolve(strict=False) == path,
                "absolute resolved input paths required")
        require(all(separate(path, other) for other in roots[:i]), "checkout paths must be separate")
    require(output.is_absolute() and output.suffix.lower() == ".zip", "absolute ZIP output required")
    output = output.parent.resolve(strict=True) / output.name
    require(output.parent.is_dir() and not os.path.lexists(output) and
            all(separate(output, path) for path in roots), "fresh ZIP outside checkouts required")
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


def spectral_source_observations(root):
    from qualify_esp_dsp_spectral import source_observations
    return source_observations(root)


def validate_spectral_result(result):
    # Use the same strict parser as the child; no duplicate abbreviated numeric gate.
    from qualify_esp_dsp_spectral import parse_result
    return parse_result(json.dumps(result, allow_nan=False))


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
        if name == "dsp_spectral":
            require(dsp is not None and receipt.get("dsp_checkout") == dsp and
                    receipt.get("kind") == "esp-dsp-host-ansi-spectral-research" and
                    receipt.get("checkout_unchanged") is True and receipt.get("vendor_headers") == headers and
                    receipt.get("first_party_inputs") == first and
                    receipt.get("actual_backend_execution") == "HOST_ANSI_ONLY" and
                    receipt.get("sanitizers") == ["address", "undefined"] and
                    receipt.get("leak_detection_enabled") is True and receipt.get("network_used") is False and
                    all(receipt.get(k) == "NOT_RUN" for k in
                        ("physical", "ae32_execution", "product_composition", "hardware_performance",
                         "sdk_config_native_abi", "license_release_approval")),
                    "DSP host-only identity and scope")
            # Receipt validator in the child verifies every spectral vector and gate.
            validate_spectral_result(receipt.get("harness_result"))
        else:
            from run_optimization_comparison import ARGV_CONTROL, projected_argv_pair_matches
            comparison = receipt.get("comparison")
            require(sdk is not None and receipt.get("sdk_checkout") == sdk and
                    receipt.get("kind") == "canonical-esp32-optimization-variant-observation" and
                    receipt.get("checkouts_unchanged") is True and
                    all(receipt.get(k) == "NOT RUN" for k in ("physical", "hil", "product_qualification", "LTO",
                        "target_timing", "runtime_behavior", "full_toolchain_package_lock")) and
                    isinstance(comparison, dict) and comparison.get("status") == "PASS" and
                    all(comparison.get(k) is True for k in (
                        ARGV_CONTROL,
                        "same_non_optimization_config_values", "same_generated_specs",
                        "same_link_response_path_view", "same_structural_inputs", "same_source_date_epoch",
                        "same_direct_archive_inventory")),
                    "optimization observation identity and scope")
            builds = receipt.get("builds")
            require(isinstance(builds, dict) and set(builds) == {"size", "performance"}, "optimization build inventory")
            related = {}
            for label, child in builds.items():
                require(child.get("status") == "PASS" and type(child.get("returncode")) is int and
                        child["returncode"] == 0, "optimization child not PASS: " + label)
                evidence = child["evidence"]
                require(evidence.get("optimization_profile") == label and
                        evidence.get("effective_optimization") == ("-Os" if label == "size" else "-O2"),
                        "profile flag evidence mismatch: " + label)
                for path, metadata in (("esp32/qualification_audit.json", evidence["receipt"]),
                                       *((n, evidence["logs"][n]) for n in ("native.stdout.log", "native.stderr.log"))):
                    file = OPT_DIR + "/" + label + "/" + path
                    observed = bounded_artifact(scratch, file)
                    require(observed == metadata, "optimization audit/log digest mismatch: " + file)
                    related[file] = observed
            require(projected_argv_pair_matches(
                        builds["size"]["evidence"]["first_party_expanded_argv"],
                        builds["performance"]["evidence"]["first_party_expanded_argv"]),
                    "first-party argv/profile marker evidence mismatch")
            row["related_evidence"] = related
        row.update({"receipt": relative, **digest(scratch / relative)})
    except (OSError, ValueError, KeyError, TypeError, AttributeError, ImportError) as exc:
        row.update({"status": "FAIL", "reason": str(exc)})


def not_run(name, reason):
    return {"name": name, "status": "NOT RUN", "returncode": None, "reason": reason}


def preflight_failure(name, scratch, reason):
    (scratch / (name + ".stdout.log")).write_bytes(b"")
    (scratch / (name + ".stderr.log")).write_text(reason + "\n", encoding="utf-8")
    return {"name": name, "status": "FAIL", "returncode": None, "reason": reason, "executed": False}


def commands(root, commit, dsp, scratch):
    python = sys.executable
    result = {name: [python, "-B", str(root / file)] for name, file in FIXTURES.items()}
    if dsp is not None:
        result["dsp_spectral"] = [python, "-B", str(root / "tools/qualify_esp_dsp_spectral.py"),
            "--source-root", str(root), "--source-commit", commit, "--esp-dsp", str(dsp),
            "--output", str(scratch / DSP_RECEIPT)]
    result["optimization"] = [python, "-B", str(root / "tools/run_optimization_comparison.py"),
        "--source-commit", commit, "--output", str(scratch / OPT_DIR)]
    return result


def selected_steps(dsp_requested, opt_requested):
    return REQUIRED + (DSP if dsp_requested else ()) + (OPT if opt_requested else ())


def execute_steps(root, source, dsp_path, dsp, headers, first, sdk, scratch, env,
                  dsp_requested, opt_requested, preflight=None, runner=run_step):
    command = commands(root, source["commit"], dsp_path, scratch)
    selected = selected_steps(dsp_requested, opt_requested)
    steps = {}
    interrupted = False
    for name in LOG_STEPS:
        reason = None
        if interrupted:
            reason = "batch interrupted"
        elif name not in selected:
            reason = "optional research step not requested"
        elif name == "dsp_spectral" and any(steps[n]["status"] != "PASS" for n in REQUIRED + DSP[:-1]):
            reason = "spectral or batch fixture not passed"
        elif name == "optimization" and any(steps[n]["status"] != "PASS" for n in REQUIRED + OPT[:-1]):
            reason = "optimization or batch fixture not passed"
        if reason:
            steps[name] = not_run(name, reason)
            continue
        print("DSP/optimization research step:", name, flush=True)
        try:
            if name in (preflight or {}):
                row = preflight_failure(name, scratch, preflight[name])
            else:
                row = runner(name, command[name], scratch, env, LIMITS[name])
                require(isinstance(row, dict) and row.get("name") == name and row.get("status") in
                        ("PASS", "FAIL", "TIMEOUT", "INTERRUPTED"), "invalid step result")
                if row["status"] == "PASS":
                    require(type(row.get("returncode")) is int and row["returncode"] == 0,
                            "inconsistent passing child status")
                if name in RECEIPTS:
                    check_receipt(row, scratch, source, dsp, headers, first, sdk)
        except (OSError, ValueError, TypeError, KeyError, subprocess.SubprocessError) as exc:
            row = {"name": name, "status": "FAIL", "returncode": None, "reason": str(exc)}
        steps[name] = row
        interrupted = row["status"] == "INTERRUPTED"
        print(f"{name}: {row['status']}", flush=True)
    steps.update({name: not_run(name, reason) for name, reason in EXCLUDED.items()})
    return steps


def batch_passed(steps, unchanged, dsp_requested, opt_requested):
    selected = selected_steps(dsp_requested, opt_requested)
    return (unchanged is True and (dsp_requested or opt_requested) and
            set(steps) == set(LOG_STEPS) | set(EXCLUDED) and
            all(steps[n]["status"] == ("PASS" if n in selected else "NOT RUN") for n in LOG_STEPS) and
            all(steps[n]["status"] == "NOT RUN" for n in EXCLUDED))


def write_evidence(scratch, output, summary):
    """Allowlisted bounded logs and receipts only; retain failed child evidence."""
    require(not os.path.lexists(output), "archive output already exists")
    allowlist = (*RECEIPTS.values(), *OPT_EVIDENCE,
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
    write_json(scratch / "sha256-manifest.json",
               {"algorithm": "SHA-256", "note": "Manifest itself is not hashed", "files": observed})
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
    parser.add_argument("--esp-dsp", type=Path, help="existing exact ESP-DSP checkout for host spectral parity")
    parser.add_argument("--optimization", action="store_true", help="opt-in size/performance build; activated candidate SDK required")
    parser.add_argument("--output", required=True, type=Path, help="fresh absolute ZIP")
    args = parser.parse_args(argv)
    scratch = None
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        dsp_requested = args.esp_dsp is not None
        require(dsp_requested or args.optimization, "select at least one research experiment")
        os.environ.update(GIT_OPTIONAL_LOCKS="0", PYTHONDONTWRITEBYTECODE="1")
        dsp_path, sdk_path = None, None
        preflight = {}
        if dsp_requested:
            if args.esp_dsp.is_absolute():
                dsp_path = args.esp_dsp.resolve(strict=False)
            else:
                preflight["dsp_spectral"] = "absolute ESP-DSP checkout required"
        if args.optimization:
            value = os.environ.get("IDF_PATH")
            if value and Path(value).is_absolute():
                sdk_path = Path(value).resolve(strict=False)
            else:
                preflight["optimization"] = "activate existing candidate SDK; absolute IDF_PATH required"
        output = safe_paths(ROOT, dsp_path, sdk_path, args.output)
        source = verify_checkout(ROOT, args.source_commit)
        dsp, headers, first, sdk = None, None, None, None
        if dsp_path is not None:
            try:
                require(dsp_path.name == "esp-dsp" and dsp_path.is_dir(), "existing separate esp-dsp checkout required")
                dsp, headers = vendor_identity(dsp_path), pinned_headers(dsp_path)
                first = spectral_source_observations(ROOT)
            except (OSError, ValueError, ImportError, subprocess.SubprocessError) as exc:
                preflight["dsp_spectral"] = str(exc)
        if sdk_path is not None:
            try:
                require((sdk_path / "tools/idf.py").is_file() and (sdk_path / "tools/cmake/project.cmake").is_file(),
                        "missing native SDK files")
                sdk = verify_checkout(sdk_path, CANDIDATE)
                require(sdk["tree"] == SDK_TREE, "candidate SDK tree mismatch")
            except (OSError, ValueError, subprocess.SubprocessError) as exc:
                preflight["optimization"] = str(exc)
        temp = Path("/tmp").resolve(strict=True)
        require(all(not temp.is_relative_to(p) for p in (ROOT, dsp_path, sdk_path) if p is not None),
                "temporary root inside a checkout")
        scratch = Path(tempfile.mkdtemp(prefix="luma-dsp-opt-research-", dir=temp)).resolve()
        print("Opt-in host spectral and size/performance build observations; no downloads or board access.", flush=True)
        print("Scratch retained at", scratch, flush=True)
        env = dict(os.environ, PYTHONUNBUFFERED="1", IDF_COMPONENT_MANAGER="0")
        if sdk_path is not None:
            env["IDF_PATH"] = str(sdk_path)
        steps = execute_steps(ROOT, source, dsp_path, dsp, headers, first, sdk, scratch, env,
                              dsp_requested, args.optimization, preflight)
        summary = {"schema": 1, "kind": "local-dsp-optimization-research-batch-only",
                   "source_checkout": source, "dsp_checkout": dsp, "dsp_headers": headers,
                   "first_party_inputs": first, "sdk_checkout": sdk,
                   "scratch": str(scratch), "steps": steps, "dsp_requested": dsp_requested,
                   "optimization_requested": args.optimization,
                   "required_steps": list(selected_steps(dsp_requested, args.optimization)),
                   "status_scope": "selected research steps only", "full_host": "NOT RUN",
                   "native_firmware_execution": "NOT RUN", "network_runtime": "NOT RUN",
                   "physical": "NOT RUN", "hil": "NOT RUN", "product": "NOT RUN", "release": "NOT RUN",
                   "flash_authorized": False,
                   "scope_note": "Bounded host ANSI spectral observation and fresh isolated optimization builds, not target DSP execution, hardware timing, full reproducibility, LTO or product qualification. EV132-EV134 evidence retained, not replayed."}
        try:
            require(verify_checkout(ROOT, args.source_commit) == source and
                    (dsp is None or vendor_identity(dsp_path) == dsp and pinned_headers(dsp_path) == headers) and
                    (first is None or spectral_source_observations(ROOT) == first) and
                    (sdk is None or verify_checkout(sdk_path, CANDIDATE) == sdk),
                    "checkout identity changed during batch")
            require(not preflight, "one or more requested checkout identities could not be validated")
            summary["checkouts_unchanged"] = True
        except (OSError, ValueError, ImportError, subprocess.SubprocessError) as exc:
            summary["checkouts_unchanged"] = False
            summary["checkout_error"] = str(exc)
        summary["status"] = "PASS" if batch_passed(steps, summary["checkouts_unchanged"], dsp_requested, args.optimization) else "FAIL"
        write_evidence(scratch, output, summary)
        print(json.dumps({"status": summary["status"], "archive": str(output), "scratch": str(scratch)}, indent=2), flush=True)
        return 0 if summary["status"] == "PASS" else 1
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        print(f"DSP/optimization research rejected: {exc}", file=sys.stderr)
        if scratch is not None:
            print("Scratch retained at", scratch, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
