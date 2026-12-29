#!/usr/bin/env python3
"""Local compile/link and read-only audit; never flash, provision or install SDK."""
import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
from audit_qualification import audit, Rejected

CANDIDATE = "051e4c4eb20346e043cdd47bc388fde75ff8af63"
ROOT = Path(__file__).resolve().parents[1]


def git_text(tree, *args):
    return subprocess.check_output(["git", "-C", str(tree), *args], text=True, timeout=60).rstrip("\n")


def verify_checkout(tree, expected):
    """Require a real complete, clean checkout at the requested commit."""
    if not re.fullmatch(r"[0-9a-f]{40}", expected):
        raise Rejected("expected full Git commit SHA")
    if Path(git_text(tree, "rev-parse", "--show-toplevel")).resolve() != tree:
        raise Rejected("not the requested checkout root")
    if git_text(tree, "rev-parse", "HEAD") != expected:
        raise Rejected("checkout commit mismatch")
    if git_text(tree, "status", "--porcelain", "--untracked-files=normal", "--ignore-submodules=none"):
        raise Rejected("checkout working tree is not clean")
    # -v marks assume-unchanged by lowercase and sparse/skip-worktree by S.
    # Neither is acceptable for verified-source qualification. Use NUL records.
    paths = [p for p in git_text(tree, "ls-files", "-v", "-z").split("\0") if p]
    if not paths or any(not p.startswith("H ") or not (tree / p[2:]).exists() for p in paths):
        raise Rejected("checkout incomplete or masked paths")
    submodules = git_text(tree, "submodule", "status", "--recursive")
    if any(not line.startswith(" ") for line in submodules.splitlines()):
        raise Rejected("checkout submodules absent or different")
    return {"commit": expected, "tree": git_text(tree, "rev-parse", "HEAD^{tree}"),
            "submodule_status": submodules}


def record_output_audit(out, target, sdk, source_identity, sdk_identity, *, source_root=ROOT):
    # Original files remain intact if audit fails. Never overwrite a prior receipt.
    report = audit(out, target, sdk, source_root)
    report["source_checkout"] = source_identity
    report["sdk_checkout"] = sdk_identity
    with (out / "qualification_audit.json").open("x", encoding="utf-8") as stream:
        json.dump(report, stream, indent=2, sort_keys=True)
        stream.write("\n")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=("esp32", "esp32c3"), required=True)
    parser.add_argument("--output", type=Path, required=True, help="new parent/target build directory")
    parser.add_argument("--source-commit", required=True, help="exact full expected Luma Git commit SHA")
    args = parser.parse_args()
    sdk_value = os.environ.get("IDF_PATH")
    if not sdk_value:
        parser.error("IDF_PATH required; activate a verified SDK environment first")
    sdk = Path(sdk_value).resolve()
    if not (sdk / "tools/idf.py").is_file() or not (sdk / "tools/cmake/project.cmake").is_file():
        parser.error("missing native SDK files")
    try:
        source_identity = verify_checkout(ROOT, args.source_commit)
        sdk_identity = verify_checkout(sdk, CANDIDATE)
    except (OSError, Rejected, subprocess.SubprocessError) as exc:
        parser.error(f"checkout verification failed: {exc}")
    out = args.output.resolve()
    if out.name != args.target or out == ROOT or ROOT in out.parents or out == sdk or sdk in out.parents or out.exists():
        parser.error("output must be a new directory outside the repository and SDK named for the target")
    out.mkdir(parents=True, exist_ok=False)
    command = [sys.executable, str(sdk / "tools/idf.py"), "-G", "Ninja", "-C", str(ROOT / "firmware"), "-B", str(out),
               "-DLUMA_BUILD_MODE=qualification", "-DIDF_TARGET=" + args.target,
               "-DSDKCONFIG=" + str(out / "sdkconfig"), "build"]
    print("Qualification only; no flash or release. SDK", CANDIDATE, flush=True)
    print("Luma source", source_identity["commit"], flush=True)
    print(command, flush=True)
    # Native build failure remains failure. No retry, fallback or flash action.
    result = subprocess.run(command, check=False).returncode
    if result:
        return result
    # Compile/link success is distinct from output acceptance. An audit failure
    # leaves the original build intact for diagnosis and must not return PASS.
    try:
        if verify_checkout(ROOT, args.source_commit) != source_identity or verify_checkout(sdk, CANDIDATE) != sdk_identity:
            raise Rejected("checkout changed during build")
        record_output_audit(out, args.target, sdk, source_identity, sdk_identity)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, struct.error, subprocess.SubprocessError) as exc:
        print(f"qualification build succeeded; output audit rejected: {exc}", file=sys.stderr)
        return 1
    print("Qualification output structural audit passed; product/release gates NOT RUN", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
