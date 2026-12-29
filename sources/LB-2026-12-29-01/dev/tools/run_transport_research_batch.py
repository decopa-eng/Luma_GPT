#!/usr/bin/env python3
"""Focused EV132 transport link and optional DSP host-ANSI evidence; never install or flash."""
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
from build_qualification import CANDIDATE, verify_checkout

ROOT = Path(__file__).resolve().parents[1]
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
MQTT_COMMIT = "2c3e1e0942afcc5b3cea2710ffe220fe699da02a"
MQTT_TREE = "f3b5a05eccfc42412d055f7afed8c02859565918"
WRAPPER_COMMIT = "0f5afa2f5be33f4f4979238041d5c38f3694ed13"
WRAPPER_TREE = "787af03eda6a982e1988afa3979b544c022e37e2"
CJSON_COMMIT = "b2890c8d76bbb64e710585ebc0a917196b9c67e7"
CJSON_TREE = "ab2a8925131e889e06c7925f3fcd613ce094c1dd"
DSP_COMMIT = "a53a0756833c045311ea1d79a2badf495cdfde4c"
DSP_TREE = "f68540c0dfc7b312e8b750b3e1916b7634e6268a"
FIXTURES = (
    ("fixture_sdk_transport", "tests/qualification/test_sdk_transport_qualification.py"),
    ("fixture_managed_components", "tests/qualification/test_managed_components_qualification.py"),
    ("fixture_dsp_host", "tests/qualification/test_esp_dsp_host.py"),
    ("fixture_transport_batch", "tests/qualification/test_transport_research_batch.py"),
)
TRANSPORT_BUILD = "sdk-transport/esp32"
MANAGED_BUILD = "managed-components/esp32"
TRANSPORT_RECEIPT = TRANSPORT_BUILD + "/sdk_transport_qualification.json"
MANAGED_RECEIPT = MANAGED_BUILD + "/managed_components_qualification.json"
DSP_RECEIPT = "esp-dsp-host.json"
REQUIRED = tuple(name for name, _ in FIXTURES) + ("sdk_transport",)
OPTIONAL = ("managed_components", "dsp_host_ansi")
LOG_STEPS = REQUIRED + OPTIONAL
EXCLUDED = {
    "full_host": "full GCC/Clang product regression not selected",
    "prior_native_research": "EV131A exact evidence retained; not replayed here",
    "esp_dsp_native": "native DSP/AE32 build/execution not selected",
    "network_runtime": "no transport execution or interoperability",
    "physical": "no board access, provisioning or pin actuation",
    "release": "no release/merge/qualification authorization",
}
LIMITS = dict.fromkeys((n for n, _ in FIXTURES), 900)
LIMITS.update({"sdk_transport": 14400, "managed_components": 14400, "dsp_host_ansi": 1800})
RECEIPTS = {"sdk_transport": TRANSPORT_RECEIPT, "managed_components": MANAGED_RECEIPT,
            "dsp_host_ansi": DSP_RECEIPT}
MAX_JSON = 4 * 1024 * 1024
MAX_LOG = 64 * 1024 * 1024


def local_json(scratch, relative):
    path = scratch / relative
    require(ordinary_file(scratch, relative) and 0 < path.stat().st_size <= MAX_JSON,
            "missing, aliased or oversized JSON receipt: " + relative)
    value = strict_json(path.read_bytes())
    require(isinstance(value, dict), "invalid JSON receipt shape: " + relative)
    return value


def identity(value, commit, tree):
    return isinstance(value, dict) and value.get("commit") == commit and value.get("tree") == tree


def sdk_projection(value, sdk):
    """SDK-integrated transport receipt extends the strict Git identity."""
    return isinstance(value, dict) and {k: value.get(k) for k in sdk} == sdk


def check_receipt(row, scratch, source, sdk, transport_sdk):
    if row["status"] != "PASS":
        return
    try:
        name = row["name"]
        relative = RECEIPTS[name]
        receipt = local_json(scratch, relative)
        require(type(receipt.get("schema")) is int and receipt["schema"] == 1 and
                receipt.get("status") == "PASS" and receipt.get("source_checkout") == source and
                receipt.get("flash_authorized") is False,
                "receipt identity/status/scope: " + name)
        if name == "dsp_host_ansi":
            require(receipt.get("kind") == "esp-dsp-host-ansi-numeric-research" and
                    identity(receipt.get("dsp_checkout"), DSP_COMMIT, DSP_TREE) and
                    receipt.get("actual_backend_execution") == "HOST_ANSI_ONLY" and
                    all(receipt.get(k) == "NOT_RUN" for k in
                        ("physical", "hardware_performance", "ae32_execution", "product_composition")) and
                    receipt.get("network_used") is False, "DSP host-only identity and scope")
        else:
            value = receipt.get("sdk_checkout")
            require(sdk_projection(value, sdk) and receipt.get("target") == "esp32" and
                    receipt.get("physical") == receipt.get("product_composition") == "NOT RUN" and
                    receipt.get("managed_component_manager") == "disabled" and
                    receipt.get("elf_bin_content_equivalence") == "NOT ATTESTED",
                    "transport checkout or scope mismatch: " + name)
            if name == "sdk_transport":
                require(value == transport_sdk, "SDK transport enriched input evidence mismatch")
                require(receipt.get("kind") == "sdk-transport-qualification-compile-link-only" and
                        all(receipt.get(k) == "NOT RUN" for k in (
                            "tls_psa_runtime", "websocket_runtime", "authentication_authorization",
                            "certificate_hostname_time_policy_runtime", "network_interoperability",
                            "credentials_provisioning", "security_release_approval")),
                        "SDK transport receipt runtime scope")
            else:
                wrapper = receipt.get("cjson_wrapper_checkout")
                require(value == sdk, "managed components SDK identity mismatch")
                require(receipt.get("kind") == "managed-components-qualification-compile-link-only" and
                        receipt.get("managed_component_manager") == "disabled" and
                        identity(receipt.get("mqtt_checkout"), MQTT_COMMIT, MQTT_TREE) and
                        identity(wrapper, WRAPPER_COMMIT, WRAPPER_TREE) and
                        identity(wrapper.get("nested_cjson"), CJSON_COMMIT, CJSON_TREE) and
                        receipt.get("mqtt_tls_connection_session_event_fragment_outbox_behavior") == "NOT RUN" and
                        receipt.get("cjson_parse_print_allocation_limits_runtime") == "NOT RUN" and
                        receipt.get("license_release_approval") == "NOT RUN" and
                        receipt.get("registry_artifact_hash_lockfile_release_pins") == "NOT ATTESTED",
                        "managed component receipt identity/runtime scope")
        row.update({"receipt": relative, **digest(scratch / relative)})
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
        row.update({"status": "FAIL", "reason": str(exc)})


def requested_steps(mqtt, wrapper, dsp):
    require((mqtt is None) == (wrapper is None), "--mqtt and --cjson-wrapper must be supplied together")
    return {"managed_components": mqtt is not None, "dsp_host_ansi": dsp is not None}


def commands(root, commit, scratch, mqtt=None, wrapper=None, dsp=None):
    requested = requested_steps(mqtt, wrapper, dsp)
    python, tools = sys.executable, root / "tools"
    command = {name: [python, "-B", str(root / path)] for name, path in FIXTURES}
    command["sdk_transport"] = [python, "-B", str(tools / "qualify_sdk_transport.py"),
                                "--source-commit", commit, "--output", str(scratch / TRANSPORT_BUILD)]
    if requested["managed_components"]:
        command["managed_components"] = [python, "-B", str(tools / "qualify_managed_components.py"),
                                         "--source-commit", commit, "--mqtt", str(mqtt),
                                         "--cjson-wrapper", str(wrapper), "--output", str(scratch / MANAGED_BUILD)]
    if requested["dsp_host_ansi"]:
        command["dsp_host_ansi"] = [python, "-B", str(tools / "qualify_esp_dsp_host.py"),
                                    "--source-root", str(root), "--source-commit", commit, "--esp-dsp", str(dsp),
                                    "--output", str(scratch / DSP_RECEIPT)]
    return command


def not_run(name, reason):
    return {"name": name, "status": "NOT RUN", "returncode": None, "reason": reason}


def execute_steps(root, source, sdk, transport_sdk, scratch, env, mqtt=None, wrapper=None, dsp=None, runner=run_step):
    command = commands(root, source["commit"], scratch, mqtt, wrapper, dsp)
    requested = requested_steps(mqtt, wrapper, dsp)
    steps = {}
    interrupted = False
    fixture_for = {"sdk_transport": "fixture_sdk_transport", "managed_components": "fixture_managed_components",
                   "dsp_host_ansi": "fixture_dsp_host"}
    for name in LOG_STEPS:
        reason = None
        if interrupted:
            reason = "batch interrupted"
        elif name in OPTIONAL and not requested[name]:
            reason = "optional exact local checkout(s) not supplied"
        elif name in fixture_for and (steps[fixture_for[name]]["status"] != "PASS" or
                                     steps["fixture_transport_batch"]["status"] != "PASS"):
            reason = "corresponding candidate or batch fixture not passed"
        if reason is not None:
            steps[name] = not_run(name, reason)
            continue
        print("Transport research step:", name, flush=True)
        try:
            if name in ("sdk_transport", "managed_components"):
                (scratch / RECEIPTS[name]).parent.parent.mkdir(exist_ok=False)
            row = runner(name, command[name], scratch, env, LIMITS[name])
            require(isinstance(row, dict) and row.get("name") == name and row.get("status") in
                    ("PASS", "FAIL", "TIMEOUT", "INTERRUPTED"), "invalid step result")
            if row["status"] == "PASS":
                require(type(row.get("returncode")) is int and row["returncode"] == 0,
                        "inconsistent passing child exit status")
            if name in RECEIPTS:
                check_receipt(row, scratch, source, sdk, transport_sdk)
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
            all(steps[n]["status"] == ("PASS" if requested[n] else "NOT RUN") for n in OPTIONAL) and
            all(steps[n]["status"] == "NOT RUN" for n in EXCLUDED))


def write_evidence(scratch, output, summary):
    """Precisely allowlist logs and receipts; verify lengths, SHA256 and CRC after writing."""
    require(not os.path.lexists(output), "archive output already exists")
    exact = (*RECEIPTS.values(), *(n + suffix for n in LOG_STEPS for suffix in (".stdout.log", ".stderr.log")))
    names, rejected = [], []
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
    # A PASS is not archiveable without its explicit raw logs and (for a
    # qualification step) the already validated receipt at the same digest.
    for name in LOG_STEPS:
        row = summary["steps"][name]
        if row["status"] != "PASS":
            continue
        expected = [name + ".stdout.log", name + ".stderr.log"]
        if name in RECEIPTS:
            relative = RECEIPTS[name]
            expected.append(relative)
            if relative in names and digest(scratch / relative) != {k: row.get(k) for k in ("sha256", "bytes")}:
                summary["status"] = "FAIL"
                summary.setdefault("archive_digest_mismatches", []).append(relative)
        missing = [n for n in expected if n not in names]
        if missing:
            summary["status"] = "FAIL"
            summary.setdefault("archive_missing_artifacts", []).extend(missing)
    summary["included_evidence"] = sorted(names)
    write_json(scratch / "summary.json", summary)
    names.append("summary.json")
    manifest = {"algorithm": "SHA-256", "note": "Manifest itself is not hashed",
                "files": {n: digest(scratch / n) for n in sorted(names)}}
    write_json(scratch / "sha256-manifest.json", manifest)
    expected = {**manifest["files"], "sha256-manifest.json": digest(scratch / "sha256-manifest.json")}
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in sorted(expected):
            archive.write(scratch / name, name)
    with zipfile.ZipFile(output, "r") as archive:
        require(sorted(archive.namelist()) == sorted(expected), "archive member mismatch")
        for name, metadata in expected.items():
            with archive.open(name) as stream:
                actual = hashlib.file_digest(stream, "sha256").hexdigest()
            require(actual == metadata["sha256"] and archive.getinfo(name).file_size == metadata["bytes"],
                    "archived evidence digest mismatch: " + name)


def prepare_vendor_inputs(root, sdk, output, mqtt, wrapper, dsp):
    requested_steps(mqtt, wrapper, dsp)
    paths = [root, sdk]
    vendors = []
    for label, value in (("MQTT", mqtt), ("cJSON wrapper", wrapper), ("ESP-DSP", dsp)):
        if value is None:
            vendors.append(None)
            continue
        require(value.is_absolute(), label + " checkout path must be absolute")
        path = value.resolve(strict=True)
        require(path.is_dir() and not output.is_relative_to(path), label + " path/output boundary")
        require(all(not path.is_relative_to(p) and not p.is_relative_to(path) for p in paths),
                label + " must be a separate checkout")
        paths.append(path)
        vendors.append(path)
    require(vendors[0] is None or vendors[0].name == "mqtt", "ESP-MQTT checkout must be named mqtt")
    return tuple(vendors)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True, help="exact full clean Luma candidate SHA")
    parser.add_argument("--output", type=Path, required=True, help="fresh absolute ZIP path")
    parser.add_argument("--mqtt", type=Path, help="optional exact existing ESP-MQTT checkout named mqtt")
    parser.add_argument("--cjson-wrapper", type=Path, help="optional exact idf-extra-components checkout")
    parser.add_argument("--esp-dsp", type=Path, help="optional exact existing ESP-DSP checkout for HOST ANSI only")
    args = parser.parse_args(argv)
    scratch = None
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        requested_steps(args.mqtt, args.cjson_wrapper, args.esp_dsp)
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        value = os.environ.get("IDF_PATH")
        require(value, "activate existing candidate SDK; IDF_PATH required")
        sdk_path = Path(value).resolve(strict=True)
        require((sdk_path / "tools/idf.py").is_file() and (sdk_path / "tools/cmake/project.cmake").is_file(),
                "missing native SDK files")
        require(not ROOT.is_relative_to(sdk_path) and not sdk_path.is_relative_to(ROOT),
                "source and SDK must be separate checkouts")
        output = output_path(args.output, ROOT, sdk_path)
        mqtt, wrapper, dsp = prepare_vendor_inputs(ROOT, sdk_path, output, args.mqtt, args.cjson_wrapper, args.esp_dsp)
        requested = requested_steps(mqtt, wrapper, dsp)
        source, sdk = verify_checkout(ROOT, args.source_commit), verify_checkout(sdk_path, CANDIDATE)
        require(sdk["tree"] == SDK_TREE, "candidate SDK tree mismatch")
        # Independently reproduce the full pinned SDK source observation before
        # any candidate step: the child SDK receipt extends the Git identity
        # with MbedTLS and exact selected input Git-blob/SHA256 observations.
        from qualify_sdk_transport import sdk_identity as transport_sdk_identity
        transport_sdk = transport_sdk_identity(sdk_path)
        require(sdk_projection(transport_sdk, sdk), "SDK transport preflight identity mismatch")
        temp = Path("/tmp").resolve(strict=True)
        require(all(not temp.is_relative_to(p) for p in (ROOT, sdk_path, mqtt, wrapper, dsp) if p is not None),
                "temporary root inside a checkout")
        scratch = Path(tempfile.mkdtemp(prefix="luma-transport-research-", dir=temp)).resolve()
        print("Focused research only: native compile/link; optional isolated DSP host ANSI execution. No network, board access, installation or flash.", flush=True)
        print("Scratch retained at", scratch, flush=True)
        env = dict(os.environ, IDF_PATH=str(sdk_path), PYTHONUNBUFFERED="1", IDF_COMPONENT_MANAGER="0")
        steps = execute_steps(ROOT, source, sdk, transport_sdk, scratch, env, mqtt, wrapper, dsp)
        summary = {"schema": 1, "kind": "local-transport-qualification-research-batch-only",
                   "source_checkout": source, "sdk_checkout": sdk, "sdk_transport_input_evidence": transport_sdk,
                   "scratch": str(scratch), "steps": steps,
                   "requested_optional_steps": requested,
                   "required_steps": list(REQUIRED) + [n for n in OPTIONAL if requested[n]],
                   "status_scope": "selected focused research steps only", "managed_component_manager": "disabled",
                   "full_host": "NOT RUN", "native_firmware_execution": "NOT RUN", "network_runtime": "NOT RUN",
                   "physical": "NOT RUN", "hil": "NOT RUN", "product": "NOT RUN", "release": "NOT RUN",
                   "flash_authorized": False,
                   "scope_note": "SDK transport and optional MQTT/cJSON compile/link only. Optional DSP executes selected vendor ANSI functions on host; no DSP target/AE32 execution or full host qualification. Previous source evidence not replayed."}
        try:
            require(verify_checkout(ROOT, args.source_commit) == source and verify_checkout(sdk_path, CANDIDATE) == sdk and
                    transport_sdk_identity(sdk_path) == transport_sdk,
                    "source or SDK checkout identity changed during batch")
            summary["checkouts_unchanged"] = True
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            summary["checkouts_unchanged"] = False
            summary["checkout_error"] = str(exc)
        summary["status"] = "PASS" if batch_passed(steps, summary["checkouts_unchanged"], requested) else "FAIL"
        write_evidence(scratch, output, summary)
        print(json.dumps({"status": summary["status"], "full_host": "NOT RUN", "archive": str(output),
                          "scratch": str(scratch)}, indent=2), flush=True)
        return 0 if summary["status"] == "PASS" else 1
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        print(f"transport research batch rejected: {exc}", file=sys.stderr)
        if scratch is not None:
            print("Scratch retained at", scratch, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
