#!/usr/bin/env python3
"""Run independent local qualification evidence checks; never install, flash or use a board."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import signal
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
NATIVE_RECEIPT = "esp32/qualification_audit.json"
HOST_ARCHIVE = "host/host-evidence.zip"
# Host owns tighter per-phase bounds (4 suites, up to 6 bounded phases each).
# Keep the legacy default profile and its four required steps intact.
STEPS = ("toolchain", "native", "native_guard", "host")
FIXTURES = (
    ("fixture_toolchain_packages", "tests/qualification/test_toolchain_packages.py"),
    ("fixture_native_dependencies", "tests/qualification/test_native_dependencies.py"),
    ("fixture_native_direct_edges", "tests/qualification/test_native_direct_edges.py"),
    ("fixture_native_symbols", "tests/qualification/test_native_symbols.py"),
    ("fixture_sdk_abi_probe", "tests/qualification/test_sdk_abi_probe.py"),
    ("fixture_native_header_manifest", "tests/qualification/test_native_header_manifest.py"),
    ("fixture_build_boundary", "tests/qualification/test_build_boundary.py"),
    ("fixture_output_audit", "tests/qualification/test_output_audit.py"),
    ("fixture_audit_mutants", "tests/qualification/test_audit_mutants.py"),
    ("fixture_evidence_batch", "tests/qualification/test_evidence_batch.py"),
    ("fixture_host_architecture", "tools/architecture_guard/test_host_includes.py"),
)
NATIVE_INCREMENT_STEPS = tuple(name for name, _ in FIXTURES) + (
    "toolchain", "native", "native_guard", "native_direct_edges", "native_symbols",
)
PROFILES = {"full": STEPS, "native-increment": NATIVE_INCREMENT_STEPS}
ARCHIVE_STEPS = tuple(dict.fromkeys(STEPS + NATIVE_INCREMENT_STEPS))
NATIVE_DEPENDENT = ("native_guard", "native_direct_edges", "native_symbols")
LIMITS = {name: 900 for name, _ in FIXTURES}
LIMITS.update({"toolchain": 3600, "native": 14400, "native_guard": 3600,
               "native_direct_edges": 3600, "native_symbols": 3600, "host": 200000})


class Rejected(ValueError):
    pass


def require(condition, reason):
    if not condition:
        raise Rejected(reason)


def output_path(value, root, sdk):
    require(value.is_absolute() and value.suffix.lower() == ".zip",
            "output must be an absolute ZIP file path")
    out = value.parent.resolve(strict=True) / value.name
    require(out.parent.is_dir() and not os.path.lexists(out),
            "output must be fresh in an existing directory")
    require(not out.is_relative_to(root) and not out.is_relative_to(sdk),
            "output must be outside source and SDK checkouts")
    return out


def stop_group(process):
    # SIGINT first: the host runner catches KeyboardInterrupt and kills its
    # own active subphase group. Never use a blind process-name kill.
    # SIGKILL is fallback only; host runner independently bounds subphases.
    try:
        os.killpg(process.pid, signal.SIGINT)
    except ProcessLookupError:
        pass
    try:
        process.wait(timeout=10)
    except subprocess.TimeoutExpired:
        pass
    try:
        os.killpg(process.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    try:
        return process.wait(timeout=10)
    except subprocess.TimeoutExpired:
        return None


def run_step(name, command, scratch, env, timeout):
    stdout_name, stderr_name = name + ".stdout.log", name + ".stderr.log"
    result = {"name": name, "command": command, "timeout_s": timeout,
              "stdout": stdout_name, "stderr": stderr_name, "returncode": None}
    started = time.monotonic()
    with (scratch / stdout_name).open("xb") as stdout, (scratch / stderr_name).open("xb") as stderr:
        try:
            process = subprocess.Popen(command, cwd=scratch, env=env, stdout=stdout, stderr=stderr,
                                       start_new_session=True)
            try:
                result["returncode"] = process.wait(timeout=timeout)
                result["status"] = "PASS" if result["returncode"] == 0 else "FAIL"
            except subprocess.TimeoutExpired:
                result["status"] = "TIMEOUT"
                result["returncode"] = stop_group(process)
            except KeyboardInterrupt:
                result["status"] = "INTERRUPTED"
                result["returncode"] = stop_group(process)
        except (OSError, subprocess.SubprocessError) as exc:
            result["status"] = "FAIL"
            result["reason"] = str(exc)
    result["elapsed_s"] = round(time.monotonic() - started, 3)
    return result


def ordinary_file(base, relative):
    path = base / relative
    # Only known artifacts under the fresh scratch, never follow symlinks.
    return (path.is_file() and not path.is_symlink() and
            path.resolve() == base / relative)


def check_extended_toolchain(row, scratch):
    """Opt-in support-file results are separately required in native-increment."""
    if row["status"] != "PASS":
        return
    log = scratch / "toolchain.stdout.log"
    try:
        require(ordinary_file(scratch, log.name) and log.stat().st_size <= 4 * 1024 * 1024,
                "toolchain support receipt absent or oversized")
        receipt = json.loads(log.read_text(encoding="utf-8"))
        require(isinstance(receipt, dict), "toolchain support receipt shape")
        row["partial_candidate_result"] = receipt.get("partial_candidate_result")
        support = receipt.get("xtensa_support_file_provenance")
        require(isinstance(support, dict), "missing toolchain support-file receipt")
        row["xtensa_support_file_provenance"] = support.get("status")
        require(row["partial_candidate_result"] == "PASS", "legacy partial toolchain evidence did not pass")
        require(row["xtensa_support_file_provenance"] == "PASS", "extended toolchain support evidence did not pass")
    except (OSError, ValueError) as exc:
        row["status"] = "FAIL"
        row["reason"] = str(exc)


def execute_steps(root, sdk, commit, scratch, jobs, env, runner=run_step, *, profile="full"):
    require(profile in PROFILES, "unknown evidence profile")
    python = sys.executable
    tools = root / "tools"
    commands = {
        "toolchain": [python, str(tools / "audit_toolchain_packages.py"), "--sdk", str(sdk)],
        "native": [python, str(tools / "build_qualification.py"), "--target", "esp32",
                   "--source-commit", commit, "--output", str(scratch / "esp32")],
        "native_guard": [python, str(tools / "architecture_guard/native_dependencies.py"),
                         "--root", str(root), "--build", str(scratch / "esp32"),
                         "--source-commit", commit],
        "host": [python, str(tools / "run_host_qualification.py"), "--source-commit", commit,
                 "--output", str(scratch / "host"), "--jobs", str(jobs)],
    }
    if profile == "native-increment":
        commands["toolchain"].append("--xtensa-support")
        commands.update({
            "native_direct_edges": [
                python, str(tools / "architecture_guard/native_direct_edges.py"),
                "--root", str(root), "--build", str(scratch / "esp32"),
                "--sdk", str(sdk), "--native-log", str(scratch / "native.stdout.log"),
                "--native-stderr", str(scratch / "native.stderr.log"), "--source-commit", commit,
            ],
            "native_symbols": [
                python, str(tools / "architecture_guard/native_symbols.py"),
                "--root", str(root), "--build", str(scratch / "esp32"), "--source-commit", commit,
            ],
        })
        for name, path in FIXTURES:
            commands[name] = [python, "-B", str(root / path)]
        # This tiny real-header fixture requires GCC, not a full host C++ build.
        compiler = shutil.which("g++", path=env.get("PATH", os.defpath))
        commands["fixture_host_architecture"].extend([str(root), compiler or "g++"])
    steps = {}
    interrupted = False
    for name in PROFILES[profile]:
        reason = ("batch interrupted" if interrupted else
                  "native did not pass" if name in NATIVE_DEPENDENT and steps["native"]["status"] != "PASS" else None)
        if reason is not None:
            steps[name] = {"name": name, "status": "NOT RUN", "returncode": None, "reason": reason}
            continue
        print(f"Evidence step: {name}", flush=True)
        row = runner(name, commands[name], scratch, env, LIMITS[name])
        artifact = {"native": NATIVE_RECEIPT, "host": HOST_ARCHIVE}.get(name)
        if artifact and row["status"] == "PASS" and not ordinary_file(scratch, artifact):
            row["status"] = "FAIL"
            row["reason"] = f"required evidence missing: {artifact}"
        if profile == "native-increment" and name == "toolchain":
            check_extended_toolchain(row, scratch)
        steps[name] = row
        interrupted = row["status"] == "INTERRUPTED"
        print(f"{name}: {row['status']}", flush=True)
    if profile == "native-increment":
        steps["host"] = {"name": "host", "status": "NOT RUN", "returncode": None,
                         "reason": "native-increment profile; full GCC/Clang regression not selected"}
    return steps


def profile_passed(profile, steps, checkouts_unchanged):
    """A focused pass cannot silently imply full host or all-profile coverage."""
    require(profile in PROFILES, "unknown evidence profile")
    required = set(PROFILES[profile])
    expected = required | ({"host"} if profile == "native-increment" else set())
    return (checkouts_unchanged is True and set(steps) == expected and
            all(steps[name]["status"] == "PASS" for name in required) and
            (profile != "native-increment" or steps["host"]["status"] == "NOT RUN"))


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as stream:
        while block := stream.read(1024 * 1024):
            sha.update(block)
    return {"bytes": path.stat().st_size, "sha256": sha.hexdigest()}


def write_json(path, value):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(value, stream, indent=2, sort_keys=True)
        stream.write("\n")


def write_evidence(scratch, output, summary):
    # Explicit allowlist: no ELF, firmware binary, checkout, partial build tree,
    # compiled host executables or SDK packages enter this wrapper archive.
    require(not os.path.lexists(output), "archive output already exists")
    names = ["summary.json"]
    for name in ARCHIVE_STEPS:
        for suffix in (".stdout.log", ".stderr.log"):
            relative = name + suffix
            if ordinary_file(scratch, relative):
                names.append(relative)
    for relative in (NATIVE_RECEIPT, HOST_ARCHIVE):
        if ordinary_file(scratch, relative):
            names.append(relative)
    summary["included_evidence"] = [name for name in names if name != "summary.json"]
    write_json(scratch / "summary.json", summary)
    manifest = {"algorithm": "SHA-256", "note": "Manifest itself is not hashed",
                "files": {name: digest(scratch / name) for name in sorted(names)}}
    write_json(scratch / "sha256-manifest.json", manifest)
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in sorted(names + ["sha256-manifest.json"]):
            archive.write(scratch / name, name)
    # Reading every member to EOF verifies its ZIP CRC. Ensure the bytes in
    # the archive also match our file manifest, including the manifest itself.
    expected = dict(manifest["files"])
    expected["sha256-manifest.json"] = digest(scratch / "sha256-manifest.json")
    with zipfile.ZipFile(output, "r") as archive:
        require(sorted(archive.namelist()) == sorted(expected), "archive member mismatch")
        for name, metadata in expected.items():
            with archive.open(name) as stream:
                actual = hashlib.file_digest(stream, "sha256").hexdigest()
            require(actual == metadata["sha256"] and archive.getinfo(name).file_size == metadata["bytes"],
                    "archive hash mismatch: " + name)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", type=Path, required=True, help="fresh absolute ZIP outside source and SDK")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--profile", choices=tuple(PROFILES), default="full",
                        help="full is the EV129 full-host batch; native-increment selects targeted fixtures and native audits only")
    args = parser.parse_args(argv)
    scratch = None
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        require(1 <= args.jobs <= 16, "jobs must be between 1 and 16")
        # Git read-only status should not refresh the index; also avoid Python
        # bytecode writes in source or SDK while running qualification tools.
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        from build_qualification import CANDIDATE, verify_checkout
        value = os.environ.get("IDF_PATH")
        require(value, "activate the existing candidate SDK; IDF_PATH required")
        sdk = Path(value).resolve(strict=True)
        require((sdk / "tools/idf.py").is_file() and (sdk / "tools/cmake/project.cmake").is_file(),
                "missing native SDK files")
        output = output_path(args.output, ROOT, sdk)
        source_identity = verify_checkout(ROOT, args.source_commit)
        sdk_identity = verify_checkout(sdk, CANDIDATE)
        tools = ["audit_toolchain_packages.py", "build_qualification.py",
                 "architecture_guard/native_dependencies.py"]
        if args.profile == "full":
            tools.append("run_host_qualification.py")
        else:
            tools += ["architecture_guard/native_direct_edges.py", "architecture_guard/native_symbols.py"]
        for tool in tools:
            require((ROOT / "tools" / tool).is_file(), "required batch tool missing: " + tool)
        temp_root = Path("/tmp").resolve(strict=True)
        require(not temp_root.is_relative_to(ROOT) and not temp_root.is_relative_to(sdk),
                "temporary root must be outside source and SDK")
        scratch = Path(tempfile.mkdtemp(prefix="luma-evidence-", dir=temp_root)).resolve()
        print("Qualification evidence only: no product, board, device IO, installation or flash.", flush=True)
        print("Scratch retained at", scratch, flush=True)
        env = os.environ.copy()
        env.update(IDF_PATH=str(sdk), PYTHONUNBUFFERED="1")
        steps = execute_steps(ROOT, sdk, args.source_commit, scratch, args.jobs, env, profile=args.profile)
        selected = list(PROFILES[args.profile])
        summary = {"schema": 1, "kind": "local-qualification-evidence-batch-only",
                   "source_checkout": source_identity, "sdk_checkout": sdk_identity,
                   "scratch": str(scratch), "jobs": args.jobs, "steps": steps,
                   "profile": args.profile, "required_steps": selected,
                   "status_scope": "selected profile steps only",
                   "full_host": steps["host"]["status"],
                   "physical": "NOT RUN", "hil": "NOT RUN", "product": "NOT RUN",
                   "release": "NOT RUN", "flash_authorized": False,
                   "scope_note": ("Toolchain audit is partial; native compile/structural/guard and host evidence are distinct. "
                                  + ("Focused Python/small real compiler fixtures are not full GCC or Clang regression. "
                                     "Extended toolchain support-file provenance does not prove execution or full lock."
                                     if args.profile == "native-increment" else
                                     "This is the legacy EV129 four-step full-host profile; inspect the nested host receipt for optional Clang status."))}
        try:
            require(verify_checkout(ROOT, args.source_commit) == source_identity and
                    verify_checkout(sdk, CANDIDATE) == sdk_identity, "checkout identity changed during batch")
            summary["checkouts_unchanged"] = True
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            summary["checkouts_unchanged"] = False
            summary["checkout_error"] = str(exc)
        summary["status"] = ("PASS" if profile_passed(args.profile, steps, summary["checkouts_unchanged"]) else "FAIL")
        write_evidence(scratch, output, summary)
        print(json.dumps({"status": summary["status"], "profile": args.profile,
                          "full_host": summary["full_host"], "archive": str(output),
                          "scratch": str(scratch)}, indent=2), flush=True)
        return 0 if summary["status"] == "PASS" else 1
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        print(f"evidence batch rejected: {exc}", file=sys.stderr)
        if scratch is not None:
            print("Scratch retained at", scratch, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
