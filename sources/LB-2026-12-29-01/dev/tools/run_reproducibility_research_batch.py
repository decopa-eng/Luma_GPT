#!/usr/bin/env python3
"""Focused retained EV133 diagnosis and opt-in repeat builds, not product qualification."""
import argparse
import base64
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

ROOT = Path(__file__).resolve().parents[1]
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
PRIOR_COMMIT = "a24090daabec4ae08a2d6260548430bffed1febc"
PRIOR_TREE = "e47ba0e539581d218b18751376b9682d13ec0f10"
PRIOR_REPORT_SHA256 = "a2a4d4e8ed6bd32a341bd59b81bc3561521860d78e0bf320c7a98a527b87e4de"
FIXTURES = {
    "fixture_research_batch": "tests/qualification/test_reproducibility_research_batch.py",
    "fixture_prior_diagnostic": "tests/qualification/test_analyze_ev133_reproducibility.py",
    "fixture_profile_comparison": "tests/qualification/test_reproducibility_comparison.py",
    "fixture_profile_build": "tests/qualification/test_reproducible_profile.py",
    "fixture_build_boundary": "tests/qualification/test_build_boundary.py",
}
REQUIRED = ("fixture_research_batch",)
PRIOR = ("fixture_prior_diagnostic", "prior_diagnostic")
PROFILE = ("fixture_profile_comparison", "fixture_profile_build", "fixture_build_boundary", "reproducible_profile")
LOG_STEPS = REQUIRED + PRIOR + PROFILE
LIMITS = {**dict.fromkeys(FIXTURES, 900), "prior_diagnostic": 3600, "reproducible_profile": 30000}
PRIOR_RECEIPT = "ev133-diagnosis.json"
REPRO_DIR = "reproducible-profile"
REPRO_RECEIPT = REPRO_DIR + "/reproducibility_comparison.json"
RECEIPTS = {"prior_diagnostic": PRIOR_RECEIPT, "reproducible_profile": REPRO_RECEIPT}
REPRO_EVIDENCE = tuple(REPRO_DIR + "/" + label + "/" + path
                       for label in ("repeat-a", "repeat-b")
                       for path in ("native.stdout.log", "native.stderr.log", "esp32/qualification_audit.json"))
EXCLUDED = {
    "prior_transport_research": "EV132 exact SDK/managed compile-link evidence retained, not replayed",
    "prior_dsp_host_ansi": "EV133 bounded actual ANSI evidence retained, not replayed",
    "dsp_stream_parity": "separate real-input stream parity research not selected",
    "full_host": "full GCC/Clang product regression not selected",
    "optimization_variants": "-O2/LTO variants not selected",
    "esp_dsp_native": "native DSP/AE32 build/execution not selected",
    "network_runtime": "network interoperability not selected",
    "physical": "no board access, provisioning or pin actuation",
    "release": "no release/merge/qualification authorization",
}
MAX_JSON = 32 * 1024 * 1024
MAX_LOG = 64 * 1024 * 1024
MAX_RESPONSE = 128 * 1024


def bytes_digest(raw):
    return {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}


def embedded_raw(record):
    encoded = record["raw_base64"]
    require(isinstance(encoded, str) and len(encoded) <= ((MAX_RESPONSE + 2) // 3) * 4,
            "embedded input exceeds evidence bound")
    raw = base64.b64decode(encoded, validate=True)
    require(len(raw) <= MAX_RESPONSE and record.get("raw") == bytes_digest(raw), "embedded input digest mismatch")
    return raw


def safe_paths(root, sdk, prior, output):
    roots = [root] + ([sdk] if sdk is not None else [])
    for i, path in enumerate(roots):
        require(path.is_absolute() and path.is_dir() and path.resolve(strict=True) == path,
                "existing resolved checkout paths required")
        require(all(not path.is_relative_to(other) and not other.is_relative_to(path) for other in roots[:i]),
                "source and optional SDK must be separate checkouts")
    if prior is not None:
        require(prior.is_absolute(), "absolute retained experiment path required")
        # A missing requested path is a failure of that child, not of the unrelated build experiment.
        prior = prior.resolve(strict=False)
        require(all(not prior.is_relative_to(root) and not root.is_relative_to(prior) for root in roots),
                "prior retained outputs must not be inside or contain a checkout")
        roots.append(prior)
    require(output.is_absolute() and output.suffix.lower() == ".zip", "absolute ZIP output required")
    output = output.parent.resolve(strict=True) / output.name
    require(output.parent.is_dir() and not os.path.lexists(output) and
            all(not output.is_relative_to(path) for path in roots),
            "fresh ZIP outside checkouts and retained experiment required")
    return prior, output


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


def check_receipt(row, scratch, source, sdk):
    if row["status"] != "PASS":
        return
    try:
        name = row["name"]
        relative = RECEIPTS[name]
        receipt = local_json(scratch, relative)
        require(type(receipt.get("schema")) is int and receipt["schema"] == 1 and
                receipt.get("status") == "PASS" and receipt.get("flash_authorized") is False,
                "receipt schema/status/scope: " + name)
        if name == "prior_diagnostic":
            require(receipt.get("kind") == "ev133-retained-reproducibility-diagnosis-only" and
                    receipt.get("analyzer_checkout") == source and
                    receipt.get("historical_report", {}).get("sha256") == PRIOR_REPORT_SHA256 and
                    receipt.get("historical_source_checkout", {}).get("commit") == PRIOR_COMMIT and
                    receipt.get("historical_source_checkout", {}).get("tree") == PRIOR_TREE and
                    receipt.get("historical_sdk_checkout", {}).get("commit") == CANDIDATE and
                    receipt.get("historical_sdk_checkout", {}).get("tree") == SDK_TREE and
                    receipt.get("historical_comparison_status") == "FAIL" and
                    receipt.get("historical_raw_output_differences_preserved") is True and
                    all(receipt.get(k) == "NOT RUN" for k in ("new_native_build", "physical", "firmware_execution", "product_qualification")) and
                    receipt.get("full_reproducibility") == "NOT ATTESTED",
                    "prior diagnostic identity")
        else:
            comparison = receipt.get("comparison")
            require(sdk is not None and receipt.get("source_checkout") == source and
                    receipt.get("kind") == "canonical-esp32-reproducibility-observation" and
                    receipt.get("sdk_checkout") == sdk and receipt.get("checkouts_unchanged") is True and
                    receipt.get("profile") == "C/Picolibc/-Os/IDF-reproducible" and
                    all(receipt.get(k) == "NOT RUN" for k in ("physical", "product_qualification", "optimization_variants")) and
                    isinstance(comparison, dict) and comparison.get("state") == "OBSERVED" and
                    comparison.get("same_path_normalized_inputs_observed") is True and comparison.get("full_reproducibility") == "NOT ATTESTED" and
                    comparison.get("reproducible_profile_non_path_inputs_equal") is True and
                    comparison.get("byte_reproducibility") in ("SELECTED_BYTES_EQUAL", "SELECTED_BYTES_DIFFER"),
                    "opt-in comparison identity and scope")
            builds = receipt.get("builds")
            require(isinstance(builds, dict) and set(builds) == {"repeat-a", "repeat-b"}, "comparison build inventory")
            related = {}
            raw_specs = []
            views = {}
            for label, child in builds.items():
                require(child.get("status") == "PASS" and type(child.get("returncode")) is int and
                        child["returncode"] == 0, "profile build not PASS: " + label)
                evidence = child["evidence"]
                profile = evidence["reproducible_profile"]
                require(profile.get("profile") == receipt["profile"] and
                        profile.get("byte_reproducibility") == "NOT ATTESTED BY PROFILE CHECK" and
                        profile.get("resolved_config") == {
                            "CONFIG_APP_REPRODUCIBLE_BUILD": "y", "CONFIG_COMPILER_HIDE_PATHS_MACROS": "y",
                            "CONFIG_APP_COMPILE_TIME_DATE": "n", "CONFIG_BOOTLOADER_COMPILE_TIME_DATE": "n"},
                        "per-build reproducible config marker: " + label)
                inputs = evidence["reproducible_inputs"]
                require(set(inputs) == {"toolchain/cxxflags", "toolchain/ldflags", "specs/picolibc.specs"},
                        "profile input inventory: " + label)
                raw_specs.append(embedded_raw(inputs["specs/picolibc.specs"]))
                for path in ("toolchain/cxxflags", "toolchain/ldflags"):
                    raw = embedded_raw(inputs[path])
                    require(bytes_digest(raw) == evidence["artifacts"][path], "raw response differs from artifact record: " + path)
                    views.setdefault(path, []).append(inputs[path]["path_view_sha256"])
                for path, metadata in (("esp32/qualification_audit.json", evidence["receipt"]),
                                       *((n, evidence["logs"][n]) for n in ("native.stdout.log", "native.stderr.log"))):
                    file_name = REPRO_DIR + "/" + label + "/" + path
                    observed = bounded_artifact(scratch, file_name)
                    require(observed == metadata, "profile build evidence digest mismatch: " + file_name)
                    related[file_name] = observed
            require(raw_specs[0] == raw_specs[1] and comparison.get("generated_specs_raw_equal") is True and
                    comparison.get("response_literal_root_path_views_equal") ==
                        {name: True for name in views} and all(values[0] == values[1] for values in views.values()),
                    "profile input comparison evidence mismatch")
            row["related_evidence"] = related
            row["byte_reproducibility"] = comparison["byte_reproducibility"]
        row.update({"receipt": relative, **digest(scratch / relative)})
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
        row.update({"status": "FAIL", "reason": str(exc)})


def not_run(name, reason):
    return {"name": name, "status": "NOT RUN", "returncode": None, "reason": reason}


def commands(root, commit, prior, scratch):
    python = sys.executable
    result = {name: [python, "-B", str(root / path)] for name, path in FIXTURES.items()}
    if prior is not None:
        result["prior_diagnostic"] = [python, "-B", str(root / "tools/analyze_ev133_reproducibility.py"),
            "--source-commit", commit, "--previous-output", str(prior), "--output", str(scratch / PRIOR_RECEIPT)]
    result["reproducible_profile"] = [python, "-B", str(root / "tools/run_reproducibility_comparison.py"),
        "--source-commit", commit, "--reproducible", "--output", str(scratch / REPRO_DIR)]
    return result


def selected_steps(prior_requested, profile_requested):
    return REQUIRED + (PRIOR if prior_requested else ()) + (PROFILE if profile_requested else ())


def execute_steps(root, source, sdk, prior, scratch, env, runner=run_step):
    command = commands(root, source["commit"], prior, scratch)
    selected = selected_steps(prior is not None, sdk is not None)
    steps = {}
    interrupted = False
    for name in LOG_STEPS:
        reason = None
        if interrupted:
            reason = "batch interrupted"
        elif name not in selected:
            reason = "optional research step not requested"
        elif name == "prior_diagnostic" and any(steps[n]["status"] != "PASS" for n in (*REQUIRED, PRIOR[0])):
            reason = "prior diagnostic or batch fixture not passed"
        elif name == "reproducible_profile" and any(steps[n]["status"] != "PASS" for n in (*REQUIRED, *PROFILE[:-1])):
            reason = "reproducible profile or batch fixture not passed"
        if reason:
            steps[name] = not_run(name, reason)
            continue
        print("Reproducibility research step:", name, flush=True)
        try:
            row = runner(name, command[name], scratch, env, LIMITS[name])
            require(isinstance(row, dict) and row.get("name") == name and row.get("status") in
                    ("PASS", "FAIL", "TIMEOUT", "INTERRUPTED"), "invalid step result")
            if row["status"] == "PASS":
                require(type(row.get("returncode")) is int and row["returncode"] == 0,
                        "inconsistent passing child status")
            if name in RECEIPTS:
                check_receipt(row, scratch, source, sdk)
        except (OSError, ValueError, TypeError, subprocess.SubprocessError) as exc:
            row = {"name": name, "status": "FAIL", "returncode": None, "reason": str(exc)}
        steps[name] = row
        interrupted = row["status"] == "INTERRUPTED"
        print(f"{name}: {row['status']}", flush=True)
    steps.update({name: not_run(name, reason) for name, reason in EXCLUDED.items()})
    return steps


def batch_passed(steps, unchanged, prior_requested, profile_requested):
    selected = selected_steps(prior_requested, profile_requested)
    return (unchanged is True and (prior_requested or profile_requested) and
            set(steps) == set(LOG_STEPS) | set(EXCLUDED) and
            all(steps[n]["status"] == ("PASS" if n in selected else "NOT RUN") for n in LOG_STEPS) and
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
    parser.add_argument("--prior-output", type=Path, help="retained EV133 reproducibility output, read only")
    parser.add_argument("--reproducible", action="store_true", help="opt-in two-build experiment; activated candidate SDK required")
    parser.add_argument("--output", required=True, type=Path, help="fresh absolute ZIP")
    args = parser.parse_args(argv)
    scratch = None
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        require(args.prior_output is not None or args.reproducible,
                "select at least one research experiment")
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        sdk_path = None
        if args.reproducible:
            value = os.environ.get("IDF_PATH")
            require(value, "activate existing candidate SDK for opt-in repeated-build experiment")
            sdk_path = Path(value).resolve(strict=True)
            require((sdk_path / "tools/idf.py").is_file() and (sdk_path / "tools/cmake/project.cmake").is_file(),
                    "missing native SDK files")
        prior, output = safe_paths(ROOT, sdk_path, args.prior_output, args.output)
        source = verify_checkout(ROOT, args.source_commit)
        sdk = verify_checkout(sdk_path, CANDIDATE) if sdk_path is not None else None
        require(sdk is None or sdk["tree"] == SDK_TREE, "candidate SDK tree mismatch")
        temp = Path("/tmp").resolve(strict=True)
        require(all(not temp.is_relative_to(p) for p in (ROOT, sdk_path, prior) if p is not None),
                "temporary root inside a checkout or retained experiment")
        scratch = Path(tempfile.mkdtemp(prefix="luma-repro-research-", dir=temp)).resolve()
        print("Read-only prior diagnosis and opt-in build observation; no downloads or board access.", flush=True)
        print("Scratch retained at", scratch, flush=True)
        env = dict(os.environ, PYTHONUNBUFFERED="1", IDF_COMPONENT_MANAGER="0")
        if sdk_path is not None:
            env["IDF_PATH"] = str(sdk_path)
        steps = execute_steps(ROOT, source, sdk, prior, scratch, env)
        summary = {"schema": 1, "kind": "local-reproducibility-research-batch-only", "source_checkout": source,
                   "sdk_checkout": sdk, "scratch": str(scratch), "steps": steps,
                   "prior_output": str(prior) if prior is not None else None,
                   "prior_diagnostic_requested": prior is not None, "reproducible_profile_requested": args.reproducible,
                   "required_steps": list(selected_steps(prior is not None, args.reproducible)),
                   "status_scope": "selected research steps only", "full_host": "NOT RUN",
                   "native_firmware_execution": "NOT RUN", "network_runtime": "NOT RUN",
                   "physical": "NOT RUN", "hil": "NOT RUN", "product": "NOT RUN", "release": "NOT RUN",
                   "flash_authorized": False,
                   "scope_note": "Prior EV133 diagnosis does not modify its result or claim equality. Opt-in profile observation is separate from full reproducibility or product approval. EV132 transport and EV133 DSP evidence are retained, not replayed."}
        try:
            require(verify_checkout(ROOT, args.source_commit) == source and
                    (sdk_path is None or verify_checkout(sdk_path, CANDIDATE) == sdk),
                    "checkout identity changed during batch")
            summary["checkouts_unchanged"] = True
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            summary["checkouts_unchanged"] = False
            summary["checkout_error"] = str(exc)
        summary["status"] = "PASS" if batch_passed(steps, summary["checkouts_unchanged"], prior is not None, args.reproducible) else "FAIL"
        write_evidence(scratch, output, summary)
        print(json.dumps({"status": summary["status"], "archive": str(output), "scratch": str(scratch)}, indent=2), flush=True)
        return 0 if summary["status"] == "PASS" else 1
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        print(f"reproducibility research rejected: {exc}", file=sys.stderr)
        if scratch is not None:
            print("Scratch retained at", scratch, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
