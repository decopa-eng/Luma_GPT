#!/usr/bin/env python3
"""Local compile/link and read-only audit; never flash, provision or install SDK."""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
from audit_qualification import (audit, Rejected, OPTIMIZATION_FLAGS, config_values, expand_sdk_response,
                                 read_local, require, sha, strict_json)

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


def record_output_audit(out, target, sdk, source_identity, sdk_identity, *, source_root=ROOT, libc="picolibc", optimization="size"):
    # Original files remain intact if audit fails. Never overwrite a prior receipt.
    report = audit(out, target, sdk, source_root, libc=libc, optimization=optimization)
    report["source_checkout"] = source_identity
    report["sdk_checkout"] = sdk_identity
    with (out / "qualification_audit.json").open("x", encoding="utf-8") as stream:
        json.dump(report, stream, indent=2, sort_keys=True)
        stream.write("\n")
    return report


def qualification_command(sdk, out, target, libc, reproducible=False, *, source_root=ROOT, optimization="size"):
    require(type(reproducible) is bool and libc in ("picolibc", "newlib"), "unknown qualification profile")
    require(not reproducible or libc == "picolibc", "reproducibility experiment requires Picolibc")
    require(optimization in OPTIMIZATION_FLAGS and
            (optimization == "size" or (target == "esp32" and libc == "picolibc" and reproducible)),
            "performance experiment requires reproducible Picolibc")
    command = [sys.executable, str(sdk / "tools/idf.py"), "-G", "Ninja", "-C", str(source_root / "firmware"),
               "-B", str(out), "-DLUMA_BUILD_MODE=qualification", "-DIDF_TARGET=" + target,
               "-DSDKCONFIG=" + str(out / "sdkconfig")]
    if libc == "newlib":
        command.append("-DLUMA_QUALIFICATION_LIBC=newlib")
    if reproducible:
        command.append("-DLUMA_QUALIFICATION_REPRODUCIBLE=on")
    if optimization == "performance":
        command.append("-DLUMA_QUALIFICATION_OPTIMIZATION=performance")
    return command + ["build"]


def verify_reproducible_profile(build, sdk, source_root=ROOT, *, optimization="size"):
    """Observe configured experiment, not byte reproducibility or build execution.

    The pinned SDK shares sdkconfig with its bootloader subproject. Verify its
    independent generated header as well as the application header. Timestamp
    macros must be absent, because the vendor descriptors use #ifdef.
    """
    require(optimization in OPTIMIZATION_FLAGS, "unknown reproducible optimization profile")
    maximum = 1024 * 1024
    keys = ("CONFIG_APP_REPRODUCIBLE_BUILD", "CONFIG_COMPILER_HIDE_PATHS_MACROS")
    disabled = ("CONFIG_APP_COMPILE_TIME_DATE", "CONFIG_BOOTLOADER_COMPILE_TIME_DATE")
    raw = read_local(build, "sdkconfig", maximum)
    config = config_values(raw)
    require(all(config.get(k) == "y" for k in keys) and
            all(config.get(k, "n") == "n" for k in disabled), "reproducible experiment resolved config")
    headers = {}
    for rel in ("config/sdkconfig.h", "bootloader/config/sdkconfig.h"):
        raw_header = read_local(build, rel, maximum)
        defs = {}
        for line in raw_header.decode("ascii").splitlines():
            m = re.fullmatch(r"\s*#\s*define\s+(CONFIG_[A-Z0-9_]+)(?:\s+(.*))?", line)
            if m and m[1] in (*keys, *disabled):
                require(m[1] not in defs, "duplicate reproducibility config definition")
                defs[m[1]] = m[2]
        require(all(defs.get(k) == "1" for k in keys) and all(k not in defs for k in disabled),
                "reproducibility experiment generated config header: " + rel)
        headers[rel] = {"sha256": sha(raw_header), "values": {k: defs.get(k) for k in (*keys, *disabled)}}
    # Verify effective debug-prefix flags in the original selected first-party
    # compile rows, expanding only the existing trusted SDK response role.
    rows = strict_json(read_local(build, "compile_commands.json", 128 * 1024 * 1024))
    require(isinstance(rows, list), "reproducibility compile database shape")
    project = source_root / "firmware"
    expected = {project / "main" / name for name in ("qualification_core.cpp", "qualification_main.cpp")}
    rules = {str(sdk): "/IDF", str(project): "/IDF_PROJECT", str(build): "/IDF_BUILD"}
    required = {f"-fdebug-prefix-map={source}={dest}" for source, dest in rules.items()}
    observed = {}
    hashes = {}
    for row in rows:
        cwd = Path(row["directory"]).resolve(strict=True)
        source = (cwd / row["file"]).resolve()
        if source not in expected:
            continue
        rel = source.relative_to(source_root).as_posix()
        require(rel not in observed, "duplicate reproducibility compile row")
        argv = row.get("arguments") or shlex.split(row["command"])
        require(isinstance(argv, list) and argv and all(isinstance(a, str) for a in argv),
                "reproducibility compile arguments")
        expanded = expand_sdk_response(argv, cwd, build, ("cxxflags",), hashes, "reproducibility compile")
        # Detect conflicting mappings of the same exact source root. Other
        # SDK component mappings can legitimately be more specific.
        # The three expected exact rules must occur, not merely a substring.
        for original, dest in rules.items():
            prefix = "-fdebug-prefix-map=" + original + "="
            matches = [a for a in expanded if a.startswith(prefix)]
            require(matches == [prefix + dest], "missing or conflicting debug prefix: " + dest)
        specs_file = str(build / "specs/picolibc.specs")
        specs_flags = [arg for arg in expanded if arg == "-specs" or arg.startswith("-specs=") or
                       arg == "--specs" or arg.startswith("--specs=")]
        require(specs_flags == ["-specs=" + specs_file], "missing or conflicting generated Picolibc specs")
        observed[rel] = {"required_debug_prefix_maps": sorted(required), "generated_specs_argument": specs_flags[0]}
    require(len(observed) == len(expected), "incomplete reproducible experiment compile coverage")
    return {"profile": "C/Picolibc/" + OPTIMIZATION_FLAGS[optimization] + "/IDF-reproducible", "sdkconfig_sha256": sha(raw),
            "resolved_config": {k: config.get(k, "n") for k in (*keys, *disabled)},
            "generated_config_headers": headers, "selected_first_party_compile_rows": observed,
            "response_hashes": hashes, "source_date_epoch": os.environ.get("SOURCE_DATE_EPOCH"),
            "source_date_epoch_policy": "inherited, not manipulated",
            "byte_reproducibility": "NOT ATTESTED BY PROFILE CHECK"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=("esp32",), required=True)
    parser.add_argument("--output", type=Path, required=True, help="new parent/target build directory")
    parser.add_argument("--source-commit", required=True, help="exact full expected Luma Git commit SHA")
    parser.add_argument("--libc", choices=("picolibc", "newlib"), default="picolibc",
                        help="explicit alternative for same-SDK qualification only")
    parser.add_argument("--reproducible", action="store_true",
                        help="separate canonical Picolibc experiment with SDK reproducible-build config")
    parser.add_argument("--optimization", choices=tuple(OPTIMIZATION_FLAGS), default="size",
                        help="performance is opt-in reproducible Picolibc only")
    args = parser.parse_args()
    if args.optimization == "performance" and (args.libc != "picolibc" or not args.reproducible):
        parser.error("performance experiment requires reproducible Picolibc")
    if args.reproducible and args.libc != "picolibc":
        parser.error("reproducibility experiment requires Picolibc")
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
    command = qualification_command(sdk, out, args.target, args.libc, args.reproducible, optimization=args.optimization)
    if args.libc == "newlib":
        print("Explicit same-SDK Newlib comparison; not product or fallback", flush=True)
    if args.reproducible:
        print("Explicit SDK reproducibility experiment, not canonical profile promotion", flush=True)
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
        if args.reproducible:
            print(json.dumps({"reproducible_profile": verify_reproducible_profile(out, sdk, optimization=args.optimization)}, sort_keys=True), flush=True)
        record_output_audit(out, args.target, sdk, source_identity, sdk_identity,
                            libc=args.libc, optimization=args.optimization)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, struct.error, subprocess.SubprocessError) as exc:
        print(f"qualification build succeeded; output audit rejected: {exc}", file=sys.stderr)
        return 1
    print("Qualification output structural audit passed; product/release gates NOT RUN", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
