"""Partial host guard: check active, compiler-observed C++ include edges.

Use only a trusted locally generated CMake compile database (no shell).
This is not the firmware link/ISR/SDK guard, nor a complete include scanner.
"""
import argparse
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys


class Violation(Exception):
    pass


def module(path, root, graph):
    parts = path.relative_to(root).parts if path.is_relative_to(root) else ()
    if parts[:2] == ("firmware", "components"):
        if len(parts) < 4 or parts[2] not in graph or parts[2] == "app":
            raise Violation(f"unknown component: {path}")
        return parts[2], parts[3] == "include"
    if parts[:2] == ("firmware", "main"):
        return "app", False
    if parts[:1] == ("simulator",):
        return "simulator", len(parts) >= 3 and parts[1] == "include"
    if parts[:2] == ("tests", "unit"):
        return "test", False
    return None, False


def check_trace(trace, source, cwd, root, graph):
    stack = [source]
    edges = 0
    for line in trace.splitlines():
        match = re.fullmatch(r"(\.+) (.+)", line)
        if not match:
            continue
        depth = len(match[1])
        if depth > len(stack):
            raise Violation("invalid compiler include trace depth")
        child = (cwd / match[2]).resolve(strict=True)
        parent = stack[depth - 1]
        stack[depth:] = [child]
        owner, _ = module(parent, root, graph)
        target, public = module(child, root, graph)
        if target is None or target == owner:
            continue
        if target == "test" or not public:
            raise Violation(f"private include: {owner} -> {target}: {child}")
        # Host simulator is not a firmware group. Keep its initial edge explicit.
        allowed = ["contracts"] if owner == "simulator" else graph.get(owner, [])
        if owner != "test" and (target == "simulator" or target not in allowed):
            raise Violation(f"forbidden edge: {owner} -> {target}")
        edges += 1
    return edges


def check_entry(entry, root, graph, compiler):
    cwd = Path(entry["directory"]).resolve(strict=True)
    source = (cwd / entry["file"]).resolve(strict=True)
    owner, _ = module(source, root, graph)
    if owner is None or source.suffix != ".cpp":
        raise Violation(f"unsupported host translation unit: {source}")
    argv = entry.get("arguments") or shlex.split(entry["command"])
    if Path(argv[0]).resolve(strict=True) != compiler or any(a.startswith("@") for a in argv):
        raise Violation("unsupported compiler or response file")
    if argv.count("-o") != 1 or argv.count("-c") != 1:
        raise Violation("unsupported compile command shape")
    standards = [a for a in argv if a.startswith("-std=")]
    if standards != ["-std=c++20"] or not {"-fno-exceptions", "-fno-rtti"}.issubset(argv):
        raise Violation("host language flags")
    if {"-fexceptions", "-frtti", "-Ofast", "-ffast-math"}.intersection(argv):
        raise Violation("forbidden host compiler flags")
    pos = argv.index("-o")
    del argv[pos:pos + 2]
    argv.remove("-c")
    run = subprocess.run([*argv, "-H", "-fsyntax-only"], cwd=cwd, text=True,
                         stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
    if run.returncode:
        raise Violation(f"compiler failed: {source}\n{run.stderr}")
    return check_trace(run.stderr, source, cwd, root, graph)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--database", type=Path, required=True)
    parser.add_argument("--compiler", type=Path, required=True)
    args = parser.parse_args()
    root = args.root.resolve(strict=True)
    compiler = args.compiler.resolve(strict=True)
    graph = json.loads((root / "docs/architecture/dependency-policy.json").read_text())["dependencies"]
    entries = json.loads(args.database.read_text())
    if not entries:
        raise Violation("empty compile database")
    edges = sum(check_entry(entry, root, graph, compiler) for entry in entries)
    print(f"host include guard: {len(entries)} TUs, {edges} cross-module/public test edges PASS")


if __name__ == "__main__":
    try:
        main()
    except (Violation, OSError, ValueError, KeyError, subprocess.TimeoutExpired) as exc:
        print(f"host include guard FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
