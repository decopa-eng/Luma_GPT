#!/usr/bin/env python3
"""Compare isolated ESP32 -Os and -O2 qualification builds, not run firmware.

Only the pinned SDK's existing optimization choice is used. Both profiles
enable the reproducible Picolibc candidate. No LTO, timing, target execution,
downloads, flash, product or release action is authorized by this runner.
"""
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
from audit_qualification import (OPTIMIZATION_FLAGS, OPTIMIZATION_CONFIG,
                                 config_values, expand_sdk_response, read_local,
                                 require, sha, strict_json)
from build_qualification import CANDIDATE, ROOT, verify_checkout
from run_evidence_batch import run_step
from run_reproducibility_comparison import (SDK_TREE, TOKEN, dig, fresh_output,
                                           observe, PROJECT)

PROFILES = ("size", "performance")
REPORT = "optimization_comparison.json"
OPT_TOKEN = "<EXACT_OPTIMIZATION_CHOICE>"
PERFORMANCE_MARKER_NAME = "LUMA_QUALIFICATION_PERFORMANCE"
PERFORMANCE_MARKER = "-D" + PERFORMANCE_MARKER_NAME + "=1"
ARGV_CONTROL = "same_first_party_expanded_argv_except_optimization_and_profile_marker"
# These two aliases to the size choice are in pinned SDK sdkconfig.rename
# blob b727f20c44a4408b96b6a6cfd7cd2e14c9afc422. No prefix allowlist.
ALIASES = {"CONFIG_OPTIMIZATION_LEVEL_RELEASE": OPTIMIZATION_CONFIG["size"],
           "CONFIG_COMPILER_OPTIMIZATION_LEVEL_RELEASE": OPTIMIZATION_CONFIG["size"]}
CHOICES = set(OPTIMIZATION_CONFIG.values())
ALLOWED_CONFIG_DIFFERENCES = CHOICES | set(ALIASES)
FIRST_PARTY = ("qualification_core.cpp", "qualification_main.cpp")
HEADER_PATHS = ("config/sdkconfig.h", "bootloader/config/sdkconfig.h")


def digest_json(value):
    return sha(json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii"))


def profile_config(config, profile):
    """Require the resolved app choice and its exact aliases (if present)."""
    selected = OPTIMIZATION_CONFIG[profile]
    require(config.get(selected) == "y" and all(config.get(k, "n") == "n"
            for k in CHOICES - {selected}), "wrong app optimization choice")
    require(config.get("CONFIG_LIBC_PICOLIBC") == "y" and
            config.get("CONFIG_APP_REPRODUCIBLE_BUILD") == "y" and
            config.get("CONFIG_COMPILER_HIDE_PATHS_MACROS") == "y",
            "not the reproducible Picolibc candidate")
    for key, canonical in ALIASES.items():
        if key in config:
            require(config[key] == config.get(canonical, "n"), "inconsistent optimization alias: " + key)
    return {key: config.get(key, "n") for key in sorted(ALLOWED_CONFIG_DIFFERENCES)}


def header_projection(raw, profile):
    """Keep all generated header bytes except the exact app choice defines."""
    selected = OPTIMIZATION_CONFIG[profile]
    seen, retained = {}, []
    for line in raw.decode("ascii").splitlines(keepends=True):
        m = re.fullmatch(r"\s*#\s*define\s+(CONFIG_[A-Z0-9_]+)\s+([^\r\n]+)\r?\n?", line)
        if m and m[1] in ALLOWED_CONFIG_DIFFERENCES:
            require(m[1] not in seen, "duplicate optimization header macro")
            seen[m[1]] = m[2].strip()
        else:
            retained.append(line)
    require(seen.get(selected) == "1" and not (CHOICES - {selected}) & seen.keys(),
            "generated header optimization choice")
    for key, canonical in ALIASES.items():
        if key in seen:
            require(canonical == selected and seen[key] in ("1", canonical),
                    "generated header optimization alias")
    return {"raw": dig(raw), "non_optimization_sha256": sha("".join(retained).encode("ascii")),
            "optimization_definitions": seen}


def project_argv(argv, build, profile, *, need_choice):
    """Project the own root, exact -Os/-O2 token and sole opt-in guard marker.

    Performance must carry exactly one explicit compile marker on each app
    row and size must carry none. Only this exact token is removed. Malformed,
    duplicated, split or undefining variants are rejected, and every other
    argument retains its order/count. The optimization token still occupies
    the same projected position/count; any other -O or -flto is rejected.
    This is a diagnostic, not proof of behavior or full package lock.
    """
    flag = OPTIMIZATION_FLAGS[profile]
    pattern = re.compile(re.escape(str(build)) + r"(?=$|[/\s'\"=,])")
    projected, opt_count, root_count, marker_count = [], 0, 0, 0
    for arg in argv:
        require(isinstance(arg, str) and TOKEN not in arg and OPT_TOKEN not in arg,
                "optimization projection argument")
        require(not arg.startswith("-flto"), "LTO not part of this experiment")
        if PERFORMANCE_MARKER_NAME in arg:
            require(profile == "performance" and arg == PERFORMANCE_MARKER,
                    "invalid performance profile marker")
            marker_count += 1
            continue
        if arg.startswith("-O"):
            require(arg == flag, "additional or conflicting optimization argument")
            projected.append(OPT_TOKEN)
            opt_count += 1
        else:
            normalized, count = pattern.subn(TOKEN, arg)
            projected.append(normalized)
            root_count += count
    require(not need_choice or opt_count > 0, "missing effective app optimization token")
    require(marker_count == (1 if profile == "performance" else 0),
            "missing or duplicate performance profile marker")
    return {"sha256": digest_json(projected), "arguments": len(projected),
            "raw_arguments": len(argv), "performance_profile_marker_tokens": marker_count,
            "optimization_tokens": opt_count, "build_root_replacements": root_count}


def projected_argv_pair_matches(av, bv):
    """Check both exact first-party rows and the observed marker asymmetry."""
    def valid(row, count):
        return (isinstance(row, dict) and
                isinstance(row.get("sha256"), str) and re.fullmatch(r"[0-9a-f]{64}", row["sha256"]) is not None and
                all(type(row.get(k)) is int for k in ("arguments", "raw_arguments",
                    "optimization_tokens", "performance_profile_marker_tokens")) and
                row["performance_profile_marker_tokens"] == count and
                row["raw_arguments"] == row["arguments"] + count and
                0 < row["optimization_tokens"] <= row["arguments"])
    return (isinstance(av, dict) and isinstance(bv, dict) and set(av) == set(bv) == set(FIRST_PARTY) and
            all(valid(av[name], 0) and valid(bv[name], 1) and
                all(av[name][key] == bv[name][key] for key in ("sha256", "arguments", "optimization_tokens"))
                for name in FIRST_PARTY))


def observed_first_party(build, root, profile, hashes):
    raw = read_local(build, "compile_commands.json", 128 * 1024 * 1024)
    require(dig(raw) == hashes["compile_commands.json"], "compile database drift")
    rows = strict_json(raw)
    require(isinstance(rows, list) and 0 < len(rows) <= 20000, "compile database shape")
    expected = {(root / "firmware/main" / name).resolve(): name for name in FIRST_PARTY}
    observed = {}
    response_hashes = {}
    for row in rows:
        cwd = Path(row["directory"]).resolve(strict=True)
        source = (cwd / row["file"]).resolve()
        if source not in expected:
            continue
        name = expected[source]
        require(name not in observed, "duplicate first-party compile row")
        argv = row.get("arguments") or shlex.split(row["command"])
        require(isinstance(argv, list) and argv and all(isinstance(a, str) for a in argv),
                "compile arguments")
        expanded = expand_sdk_response(argv, cwd, build, ("cxxflags",), response_hashes, "optimization compile")
        observed[name] = project_argv(expanded, build, profile, need_choice=True)
    require(set(observed) == set(FIRST_PARTY), "missing first-party compile row")
    require(all(hashes[role]["sha256"] == digest for role, digest in response_hashes.items()),
            "optimization response changed")
    return observed


def optimization_inputs(build, root, profile, observed):
    hashes = observed["artifacts"]
    config_raw = read_local(build, "sdkconfig", 1024 * 1024)
    require(dig(config_raw) == hashes["sdkconfig"], "optimization sdkconfig drift")
    config = config_values(config_raw)
    require(config == observed["config_values"], "optimization config drift")
    choice = profile_config(config, profile)
    headers = {}
    for rel in HEADER_PATHS:
        headers[rel] = header_projection(read_local(build, rel, 1024 * 1024), profile)
        require(headers[rel]["raw"]["sha256"] ==
                observed["reproducible_profile"]["generated_config_headers"][rel]["sha256"],
                "generated header differs from reproducibility observation")
    return {"optimization_profile": profile, "effective_optimization": OPTIMIZATION_FLAGS[profile],
            "resolved_optimization_values": choice,
            "first_party_expanded_argv": observed_first_party(build, root, profile, hashes),
            "optimization_headers": headers}


def observe_optimization(build, base, sdk, root, source_id, sdk_id, profile):
    result = observe(build, base, sdk, root, source_id, sdk_id, True, optimization=profile)
    inputs = optimization_inputs(build, root, profile, result)
    require(optimization_inputs(build, root, profile, result) == inputs,
            "optimization input changed during observation")
    result.update(inputs)
    return result


def differences(a, b):
    return {k: {"size": a.get(k), "performance": b.get(k)}
            for k in sorted(set(a) | set(b))
            if k not in a or k not in b or a[k] != b[k]}


def byte_differences(a, b):
    result = differences(a, b)
    for row in result.values():
        x, y = row["size"], row["performance"]
        row["performance_minus_size_bytes"] = y["bytes"] - x["bytes"] if x and y else None
    return result


def compare(a, b):
    require(a["optimization_profile"] == "size" and b["optimization_profile"] == "performance" and
            a["effective_optimization"] == "-Os" and b["effective_optimization"] == "-O2",
            "comparison optimization profile order")
    ac, bc = a["config_values"], b["config_values"]
    require(profile_config(ac, "size") == a["resolved_optimization_values"] and
            profile_config(bc, "performance") == b["resolved_optimization_values"],
            "comparison config identity")
    config_diff = differences(ac, bc)
    require(len(config_diff) <= 4096, "config difference count")
    unexpected = {k: v for k, v in config_diff.items() if k not in ALLOWED_CONFIG_DIFFERENCES}
    header_equal = all(a["optimization_headers"][k]["non_optimization_sha256"] ==
                       b["optimization_headers"][k]["non_optimization_sha256"] for k in HEADER_PATHS)
    av, bv = a["first_party_expanded_argv"], b["first_party_expanded_argv"]
    argv_equal = projected_argv_pair_matches(av, bv)
    ra, rb = a["reproducible_inputs"], b["reproducible_inputs"]
    pa, pb = a["reproducible_profile"], b["reproducible_profile"]
    same_config = not unexpected and header_equal and pa["resolved_config"] == pb["resolved_config"]
    controls = {
        ARGV_CONTROL: argv_equal,
        "same_non_optimization_config_values": same_config,
        "same_generated_specs": ra["specs/picolibc.specs"]["raw"] == rb["specs/picolibc.specs"]["raw"],
        "same_link_response_path_view": ra["toolchain/ldflags"]["path_view_sha256"] == rb["toolchain/ldflags"]["path_view_sha256"],
        "same_structural_inputs": a["structure"] == b["structure"],
        "same_source_date_epoch": pa["source_date_epoch"] == pb["source_date_epoch"] and
                                  pa["source_date_epoch_policy"] == pb["source_date_epoch_policy"],
        "same_direct_archive_inventory": set(a["component_archives"]) == set(b["component_archives"]),
    }
    # cxxflags is expanded in the first-party comparison. Retain its raw
    # digest and diagnostic view, even if the own-root path occurs there.
    raw_diff = byte_differences(a["artifacts"], b["artifacts"])
    archive_diff = byte_differences(a["component_archives"], b["component_archives"])
    return {"status": "PASS" if all(controls.values()) else "FAIL", **controls,
            "non_optimization_generated_headers_equal": header_equal,
            "configuration_differences": config_diff, "unexpected_configuration_differences": unexpected,
            "structural_input_differences": differences(a["structure"], b["structure"]),
            "raw_artifact_differences": raw_diff, "component_archive_differences": archive_diff,
            "app_bin_performance_minus_size_bytes": b["artifacts"][PROJECT + ".bin"]["bytes"] -
                                                    a["artifacts"][PROJECT + ".bin"]["bytes"],
            "boot_bin_performance_minus_size_bytes": b["artifacts"]["bootloader/bootloader.bin"]["bytes"] -
                                                     a["artifacts"]["bootloader/bootloader.bin"]["bytes"],
            "scope": "selected app first-party effective argv except exact optimization token and explicit performance guard marker, config, generated specs and audited outputs; not full compiler/package equivalence",
            "target_timing": "NOT RUN", "runtime_behavior": "NOT RUN",
            "signed_padded_size_gate": "NOT RUN", "profile_promotion": "NOT APPROVED"}


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source-commit", required=True)
    p.add_argument("--output", type=Path, required=True, help="fresh absolute directory")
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
        source_id, sdk_id = verify_checkout(ROOT, args.source_commit), verify_checkout(sdk, CANDIDATE)
        require(sdk_id["tree"] == SDK_TREE, "pinned SDK tree mismatch")
        out = fresh_output(args.output, ROOT, sdk)
        out.mkdir(exist_ok=False)
        builds = {}
        for profile in PROFILES:
            if profile == "performance" and builds["size"]["status"] == "INTERRUPTED":
                builds[profile] = {"status": "NOT RUN", "returncode": None, "reason": "interrupted first build"}
                break
            base = out / profile
            base.mkdir(exist_ok=False)
            build = base / "esp32"
            cmd = [sys.executable, "-B", str(ROOT / "tools/build_qualification.py"),
                   "--target", "esp32", "--source-commit", args.source_commit, "--output", str(build),
                   "--reproducible", "--optimization", profile]
            print("Reproducible Picolibc app optimization", OPTIMIZATION_FLAGS[profile], flush=True)
            row = run_step("native", cmd, base, env, 14400)
            if row["status"] == "PASS":
                try:
                    row["evidence"] = observe_optimization(build, base, sdk, ROOT, source_id, sdk_id, profile)
                except (OSError, ValueError, KeyError, TypeError, AttributeError,
                        struct.error, subprocess.SubprocessError) as exc:
                    row["status"], row["reason"] = "FAIL", "optimization observation rejected: " + str(exc)
            builds[profile] = row
        comparison = {"status": "NOT RUN", "reason": "one or both native observations failed"}
        if all(builds[k]["status"] == "PASS" for k in PROFILES):
            try:
                comparison = compare(*(builds[k]["evidence"] for k in PROFILES))
            except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
                comparison = {"status": "FAIL", "reason": str(exc)}
        for row in builds.values():
            if "evidence" in row:
                row["evidence"].pop("config_values", None)
        unchanged = False
        checkout_error = None
        try:
            unchanged = (verify_checkout(ROOT, args.source_commit) == source_id and
                         verify_checkout(sdk, CANDIDATE) == sdk_id)
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            checkout_error = str(exc)
        result = {"schema": 1, "kind": "canonical-esp32-optimization-variant-observation",
                  "status": "PASS" if unchanged and comparison["status"] == "PASS" else "FAIL",
                  "status_scope": "structural audit and bounded controlled app optimization input comparison",
                  "source_checkout": source_id, "sdk_checkout": sdk_id, "checkouts_unchanged": unchanged,
                  "builds": builds, "comparison": comparison, "LTO": "NOT RUN",
                  "LTO_reason": "pinned SDK has no supported COMPILER_LTO choice; no guessed global flags",
                  "target_timing": "NOT RUN", "runtime_behavior": "NOT RUN", "full_toolchain_package_lock": "NOT RUN",
                  "physical": "NOT RUN", "hil": "NOT RUN", "product_qualification": "NOT RUN", "flash_authorized": False}
        if checkout_error:
            result["checkout_error"] = checkout_error
        with (out / REPORT).open("x", encoding="utf-8") as f:
            json.dump(result, f, indent=2, sort_keys=True)
            f.write("\n")
        print(json.dumps({"status": result["status"], "output": str(out / REPORT)}, sort_keys=True))
        return 0 if result["status"] == "PASS" else 1
    except (OSError, ValueError, KeyError, TypeError, AttributeError,
            struct.error, subprocess.SubprocessError) as exc:
        print("optimization comparison rejected:", exc, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

