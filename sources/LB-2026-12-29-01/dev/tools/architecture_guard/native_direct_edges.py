"""Observe native qualification include edges from the actual GCC -H build log.

Trusted local canonical build only: no compiler replay, Ninja invocation, file
creation, device action or product qualification. GCC reports entered headers,
not all skipped include directives. The flat dependency receipt remains separate.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import struct
import sys

sys.dont_write_bytecode = True
from native_dependencies import (audit as flat_audit, MAIN_OBJECT_DIR, MAX_COMPILE_DB,
                                 SDK_API_PROBE, SDK_ABI_PROBE, NATIVE_PROBES, SOURCES, Rejected, expand_sdk_response,
                                 read_local, require, sha, strict_json)


MAX_TRACE = 16 * 1024 * 1024
SDK_COMMIT = "051e4c4eb20346e043cdd47bc388fde75ff8af63"
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
FOOTER = "Qualification output structural audit passed; product/release gates NOT RUN"
PROGRESS = re.compile(r"\[([1-9][0-9]*)/([1-9][0-9]*)\] (.+)")
TRACE = re.compile(r"(\.+) (.+)")
ENTRY = Path("firmware/main/qualification_main.cpp")
# Qualification-only direct SDK declarations in these two exact source files.
# Native SDK inclusion by portable component/app-private code is not allowed.
SDK_ENTRY_HEADERS = {"components/log/include/esp_log.h"}
SDK_PROBE_HEADERS = {
    "components/soc/esp32/include/soc/soc_caps.h",
    "components/esp_driver_rmt/include/driver/rmt_common.h",
    "components/esp_driver_rmt/include/driver/rmt_tx.h",
    "components/esp_driver_rmt/include/driver/rmt_encoder.h",
    "components/esp_driver_i2s/include/driver/i2s_common.h",
    "components/esp_driver_i2s/include/driver/i2s_std.h",
}


def trace_like(line):
    return line.lstrip().startswith((".", "!"))


def split_jobs(raw, stderr, commit):
    """Bind exact trace blocks to the two first-party Ninja object progress rows."""
    require(0 < len(raw) <= MAX_TRACE and len(stderr) <= MAX_TRACE, "native trace size")
    lines = raw.decode("utf-8", errors="strict").splitlines()
    error_lines = stderr.decode("utf-8", errors="strict").splitlines()
    require(not any(trace_like(line) for line in error_lines),
            "native include trace outside buffered stdout job")
    source = "Luma source " + commit
    sdk = "Qualification only; no flash or release. SDK " + SDK_COMMIT
    require(lines.count(source) == lines.count(sdk) == lines.count(FOOTER) == 1 and
            lines.index(sdk) < lines.index(source) < lines.index(FOOTER),
            "native trace checkout/footer markers")
    exact = {"Building CXX object " + (MAIN_OBJECT_DIR / (name + ".obj")).as_posix(): name
             for name in SOURCES}
    jobs = [(i, int(m[1]), int(m[2]), m[3]) for i, line in enumerate(lines)
            if (m := PROGRESS.fullmatch(line))]
    result = {}
    consumed = set()
    for j, (i, step, total, label) in enumerate(jobs):
        if label not in exact:
            require(not any((name + ".obj") in label for name in SOURCES),
                    "native trace unexpected qualification object job")
            continue
        name = exact[label]
        require(name not in result and j + 1 < len(jobs), "native trace duplicate/unbounded object job")
        end, following, following_total, _ = jobs[j + 1]
        require(following == step + 1 and following_total == total and
                lines.index(source) < i < end < lines.index(FOOTER),
                "native trace ambiguous job boundary")
        block = lines[i + 1:end]
        require(any(TRACE.fullmatch(line) for line in block), "native trace missing object tree")
        require(all(not trace_like(line) or TRACE.fullmatch(line) for line in block),
                "native trace malformed tree row")
        result[name] = {"step": step, "total": total, "trace": block}
        consumed.update(range(i + 1, end))
    require(set(result) == set(SOURCES), "native trace object inventory")
    require(len({v["total"] for v in result.values()}) == 1 and
            all(0 < v["step"] < v["total"] for v in result.values()),
            "native trace inconsistent build progress")
    require(not any(trace_like(line) and i not in consumed for i, line in enumerate(lines)),
            "native include trace outside target jobs")
    return result


def verify_trace_flags(raw, root, build, flat):
    """Tie -H and unambiguous include roots to exact audited first-party rows."""
    require(sha(raw) == flat["sha256"]["compile_commands.json"], "native trace compile DB hash")
    hashes = {}
    seen = set()
    for row in strict_json(raw):
        cwd = Path(row["directory"]).resolve(strict=True)
        src = (cwd / row["file"]).resolve()
        if not src.is_relative_to(root / "firmware"):
            continue
        require(cwd == build and src.parent == root / "firmware/main" and
                src.name in SOURCES and src.name not in seen, "native trace compile source")
        argv = row.get("arguments") or shlex.split(row["command"])
        argv = expand_sdk_response(argv, cwd, build, ("cxxflags",), hashes, "compile")
        require(argv.count("-H") == 1, "native compile trace flag")
        # GCC preincluded or precompiled headers need a separate parent model.
        require(not any(arg.startswith(("-include", "-imacros", "-Wp,", "-fpreprocessed", "-fpch-preprocess"))
                        or arg == "-Xpreprocessor" for arg in argv), "native trace forced/preprocessed include")
        seen.add(src.name)
    require(seen == set(SOURCES) and hashes and
            all(flat["sha256"].get(name) == digest for name, digest in hashes.items()),
            "native trace compile inventory/response hash")


def module(path, root, graph):
    parts = path.relative_to(root).parts
    if parts[:2] == ("firmware", "main"):
        return "app", False
    require(parts[:2] == ("firmware", "components") and len(parts) >= 5 and
            parts[2] in graph and parts[2] != "app", "native trace unknown first-party module")
    return parts[2], parts[3] == "include"


def checked_trace(block, source, root, build, sdk, toolchain, graph, expected):
    """Check exactly the first-party entered-header closure and observed edges."""
    stack = [source]
    seen = set()
    edges = []
    external_edges = []
    cross = 0
    notes = 0
    guards_note = False
    for line in block:
        match = TRACE.fullmatch(line)
        if not match:
            if line == "Multiple include guards may be useful for:":
                require(not guards_note, "native trace repeated diagnostic trailer")
                guards_note = True
            if line.strip():
                notes += 1
            require(not trace_like(line), "native trace malformed tree row")
            continue
        require(not guards_note, "native trace tree after diagnostics trailer")
        depth = len(match[1])
        name = match[2]
        require(depth <= len(stack) and depth <= 512 and len(name) <= 4096 and
                all(32 <= ord(ch) != 127 for ch in name) and name == name.strip(),
                "native trace depth/path")
        lexical = Path(os.path.abspath(build / name))
        child = lexical.resolve(strict=True)
        require(child.is_file(), "native trace header not a file")
        if lexical.is_relative_to(root) or child.is_relative_to(root):
            require(lexical == child, "native trace first-party path alias")
        parent = stack[depth - 1]
        stack[depth:] = [child]
        parent_local = parent.is_relative_to(root)
        child_local = child.is_relative_to(root)
        if child_local:
            require(child in expected and parent_local, "native trace unexpected first-party header/parent")
            seen.add(child)
            owner, _ = module(parent, root, graph)
            target, public = module(child, root, graph)
            require(owner == target or (public and target in graph.get(owner, [])),
                    f"native trace forbidden/private edge: {owner} -> {target}")
            if child in {root / probe for probe in NATIVE_PROBES}:
                require(parent == root / ENTRY, "native SDK declaration/ABI probe owner")
            cross += int(owner != target)
            edges.append([parent.relative_to(root).as_posix(), child.relative_to(root).as_posix()])
        elif parent_local:
            local = parent.relative_to(root)
            if child.is_relative_to(toolchain):
                external_group, external_name = "toolchain", child.relative_to(toolchain).as_posix()
            elif child.is_relative_to(sdk):
                external_group, external_name = "sdk", child.relative_to(sdk).as_posix()
                allowed = (SDK_ENTRY_HEADERS if local == ENTRY else
                           SDK_PROBE_HEADERS if local == SDK_API_PROBE else set())
                require(external_name in allowed, "native trace unauthorized direct SDK header")
            elif child == build / "config/sdkconfig.h":
                external_group, external_name = "build", "config/sdkconfig.h"
                require(local in (ENTRY, SDK_API_PROBE, SDK_ABI_PROBE), "native trace unauthorized direct generated header")
            else:
                raise Rejected("native trace unknown direct external header")
            external_edges.append([local.as_posix(), external_group, external_name])
    require(seen == expected, "native trace first-party closure differs from Ninja dependencies")
    require(edges, "native trace no first-party edges")
    return {"headers": sorted(p.relative_to(root).as_posix() for p in seen),
            "first_party_edge_observations": len(edges), "cross_module_edge_observations": cross,
            "first_party_edges": sorted({tuple(e) for e in edges}),
            "first_party_to_external_edges": sorted({tuple(e) for e in external_edges}),
            "diagnostic_line_count": notes}


def trace_file(path, build, name):
    require(path == build.parent / name and path.resolve(strict=True) == path,
            "native trace log must be the canonical fresh batch log")
    return read_local(build.parent, name, MAX_TRACE, allow_empty=name.endswith("stderr.log"))


def audit(root, build, sdk, commit, native_log, native_stderr):
    root, build, sdk = (p.resolve(strict=True) for p in (root, build, sdk))
    require(root.is_dir() and build.is_dir() and sdk.is_dir() and
            not build.is_relative_to(sdk) and not sdk.is_relative_to(build) and
            not sdk.is_relative_to(root) and not root.is_relative_to(sdk), "native trace roots")
    flat = flat_audit(root, build, commit)
    receipt_raw = read_local(build, "qualification_audit.json", 1024 * 1024)
    require(sha(receipt_raw) == flat["sha256"]["qualification_audit.json"], "native trace receipt hash")
    receipt = strict_json(receipt_raw)
    require(receipt["sdk_checkout"]["commit"] == SDK_COMMIT and receipt["sdk_checkout"]["tree"] == SDK_TREE,
            "native trace SDK identity")
    compiler_path, = receipt["compile"]["compiler_sha256"]
    compiler = Path(compiler_path).resolve(strict=True)
    require(compiler.name in ("xtensa-esp32-elf-g++", "xtensa-esp32-elf-c++") and
            compiler.parent.name == "bin", "native trace compiler root")
    toolchain = compiler.parent.parent
    require(all(not toolchain.is_relative_to(p) and not p.is_relative_to(toolchain)
                for p in (root, sdk, build)), "native trace toolchain root")
    policy_path = "docs/architecture/dependency-policy.json"
    policy_raw = read_local(root, policy_path, 1024 * 1024)
    policy = strict_json(policy_raw)
    graph = policy["dependencies"]
    require(policy["schema_version"] == 1 and policy["targets"] == ["esp32"] and
            isinstance(graph, dict) and "app" in graph and all(isinstance(v, list) and
            all(a in graph for a in v) for v in graph.values()), "native trace dependency policy")
    db = read_local(build, "compile_commands.json", MAX_COMPILE_DB)
    verify_trace_flags(db, root, build, flat)
    raw = trace_file(native_log, build, "native.stdout.log")
    stderr = trace_file(native_stderr, build, "native.stderr.log")
    blocks = split_jobs(raw, stderr, commit)
    results = []
    for unit in flat["translation_units"]:
        source = root / unit["source"]
        expected = {root / rel for rel in unit["headers"] + unit["native_sdk_api_probe_dependencies"] +
                    unit["native_sdk_abi_probe_dependencies"]}
        block = blocks[source.name]
        report = checked_trace(block["trace"], source, root, build, sdk, toolchain, graph, expected)
        report.update(source=unit["source"], object=unit["object"], ninja_step=block["step"], ninja_total=block["total"])
        results.append(report)
    require(read_local(root, policy_path, 1024 * 1024) == policy_raw and
            trace_file(native_log, build, "native.stdout.log") == raw and
            trace_file(native_stderr, build, "native.stderr.log") == stderr and
            flat_audit(root, build, commit) == flat, "native trace inputs changed during audit")
    return {"schema": 1, "kind": "native-qualification-direct-entered-header-audit", "target": "esp32",
            "source_commit": commit, "source_tree": flat["source_tree"], "sdk_commit": SDK_COMMIT,
            "sdk_tree": SDK_TREE, "direct_entered_header_edges": "PASS", "first_party_flat_closure_match": "PASS",
            "translation_units": results, "sha256": {**flat["sha256"], policy_path: sha(policy_raw),
                                                        "native.stdout.log": sha(raw), "native.stderr.log": sha(stderr)},
            "compiler_sha256": receipt["compile"]["compiler_sha256"],
            "unentered_or_skipped_directives": "NOT ATTESTED", "external_transitive_edges": "NOT ATTESTED",
            "link_isr_runtime_coverage": "NOT ATTESTED", "product_qualification": "NOT RUN", "flash_authorized": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("root", "build", "sdk", "native-log", "native-stderr"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--source-commit", required=True)
    args = parser.parse_args()
    print(json.dumps(audit(args.root, args.build, args.sdk, args.source_commit,
                           args.native_log, args.native_stderr), sort_keys=True, indent=2))


if __name__ == "__main__":
    try:
        main()
    except (Rejected, OSError, ValueError, KeyError, TypeError, AttributeError, struct.error) as exc:
        print(f"native direct include audit FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
