#!/usr/bin/env python3
"""Acquire a pinned Luma checkout, export verified source, optionally run real host tests.

Uses the owner's existing Git authentication. Never installs tools, writes a remote
ref, runs native builds, accesses devices, or uploads evidence.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import sys
import zipfile
import xml.etree.ElementTree as ET

REMOTE = "https://github.com/decopa-eng/Luma.git"
ROOT_TESTS = ("runtime_control_test", "runtime_root_test", "mqtt_preset_root_test")


def git(root, *args):
    return subprocess.check_output(["git", "-C", str(root), *args], stderr=subprocess.PIPE)


def verify(root, commit, tree):
    if not all(re.fullmatch(r"[0-9a-f]{40}", x) for x in (commit, tree)):
        raise ValueError("full lowercase Git SHA-1 commit and tree required")
    if Path(os.fsdecode(git(root, "rev-parse", "--show-toplevel").strip())).resolve() != root:
        raise ValueError("not the checkout root")
    if git(root, "rev-parse", "HEAD").strip().decode() != commit:
        raise ValueError("commit mismatch")
    if git(root, "rev-parse", "HEAD^{tree}").strip().decode() != tree:
        raise ValueError("tree mismatch")
    if git(root, "status", "--porcelain", "--untracked-files=all", "--ignored=matching", "--ignore-submodules=none"):
        raise ValueError("checkout contains modified, untracked or ignored paths")
    index = git(root, "ls-files", "-v", "-z").split(b"\0")[:-1]
    if not index or any(not entry.startswith(b"H ") for entry in index):
        raise ValueError("empty or masked index")
    entries = {}
    for record in git(root, "ls-tree", "-r", "-z", "HEAD").split(b"\0")[:-1]:
        meta, raw_path = record.split(b"\t", 1)
        mode, kind, sha = meta.decode("ascii").split()
        name = raw_path.decode("utf-8")
        path = PurePosixPath(name)
        if (kind != "blob" or mode not in ("100644", "100755") or path.is_absolute()
                or any(p in ("..", ".git") for p in path.parts) or "\\" in name
                or path.as_posix() != name or name in entries):
            raise ValueError("unsupported tree entry: " + name)
        file = root.joinpath(*path.parts)
        if any(p.is_symlink() for p in (file, *file.parents) if p != root and root in p.parents):
            raise ValueError("symlink in tracked path: " + name)
        if not file.is_file():
            raise ValueError("missing tracked file: " + name)
        data = file.read_bytes()
        actual = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
        if actual != sha:
            raise ValueError("blob byte mismatch: " + name)
        entries[name] = {"mode": mode, "git_blob": sha, "size": len(data),
                         "sha256": hashlib.sha256(data).hexdigest()}
    if {entry[2:] for entry in index} != {name.encode() for name in entries}:
        raise ValueError("index and pinned tree path sets differ")
    return entries


def export_source(root, output, entries):
    archive = output / "Luma-pinned-source.zip"
    with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_DEFLATED) as z:
        for name, entry in sorted(entries.items()):
            data = (root / name).read_bytes()
            if hashlib.sha256(data).hexdigest() != entry["sha256"]:
                raise ValueError("source changed during export: " + name)
            info = zipfile.ZipInfo(name)
            info.create_system = 3
            info.external_attr = int(entry["mode"], 8) << 16
            z.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(archive) as z:
        if len(z.namelist()) != len(entries) or set(z.namelist()) != set(entries):
            raise ValueError("archive paths differ from pinned tree")
        for name, entry in entries.items():
            if hashlib.sha256(z.read(name)).hexdigest() != entry["sha256"]:
                raise ValueError("archive byte mismatch: " + name)
    return {"name": archive.name, "sha256": hashlib.sha256(archive.read_bytes()).hexdigest(),
            "size": archive.stat().st_size, "files": len(entries)}


def run(output, receipt, name, command, cwd):
    log = output / (name + ".log")
    item = {"name": name, "command": command, "cwd": str(cwd), "log": log.name}
    receipt["steps"].append(item)
    with log.open("xb") as stream:
        result = subprocess.run(command, cwd=cwd, stdout=stream, stderr=subprocess.STDOUT, check=False,
                                env={**os.environ, "PYTHONDONTWRITEBYTECODE": "1"})
    item["exit"] = result.returncode
    item["log_sha256"] = hashlib.sha256(log.read_bytes()).hexdigest()
    print(f"{name}: exit {result.returncode}", flush=True)
    if result.returncode:
        raise RuntimeError(name + " failed; see " + log.name)


def verify_ctest_report(report, required):
    cases = ET.parse(report).getroot().findall(".//testcase")
    names = [case.get("name") for case in cases]
    if not names or len(names) != len(set(names)) or set(required) != set(names):
        raise ValueError("missing or duplicate required CTest cases")
    if any(case.find(tag) is not None for case in cases for tag in ("failure", "error", "skipped")):
        raise ValueError("CTest report contains failed or skipped cases")
    return len(cases)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--source-tree", required=True)
    parser.add_argument("--output", required=True, type=Path, help="new directory outside source")
    parser.add_argument("--checkout", type=Path, help="existing complete clean checkout; otherwise clone")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--source-only", action="store_true")
    mode.add_argument("--full", action="store_true", help="full host suite, mutants and Node reference checks")
    args = parser.parse_args()
    if not all(re.fullmatch(r"[0-9a-f]{40}", x) for x in (args.source_commit, args.source_tree)):
        parser.error("full lowercase commit and tree SHA-1 required")
    out = args.output.resolve()
    root = args.checkout.resolve() if args.checkout else out / "checkout"
    if out.exists() or (args.checkout and (out == root or root in out.parents or out in root.parents)):
        parser.error("output must be new and separate from an existing checkout")
    out.mkdir(parents=True, exist_ok=False)
    receipt = {"commit": args.source_commit, "tree": args.source_tree, "steps": [],
               "mode": "source-only" if args.source_only else "full" if args.full else "root",
               "source": "NOT VERIFIED", "host": "NOT RUN", "native": "NOT RUN"}
    try:
        if not args.checkout:
            hooks = out / "empty-hooks"
            hooks.mkdir()
            run(out, receipt, "clone", ["git", "-c", "core.autocrlf=false", "-c", "core.hooksPath=" + str(hooks),
                "clone", "--no-checkout", "--no-recurse-submodules", REMOTE, str(root)], out)
            run(out, receipt, "checkout", ["git", "-C", str(root), "-c", "core.autocrlf=false",
                "-c", "core.hooksPath=" + str(hooks), "checkout", "--detach", args.source_commit], out)
        entries = verify(root, args.source_commit, args.source_tree)
        receipt["archive"] = export_source(root, out, entries)
        if verify(root, args.source_commit, args.source_tree) != entries:
            raise ValueError("checkout changed during export")
        receipt["source"] = "VERIFIED"
        (out / "source-manifest.json").write_text(json.dumps({"commit": args.source_commit,
            "tree": args.source_tree, "files": entries}, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        if not args.source_only:
            receipt["host"] = "INCOMPLETE"
            for label, compiler in (("gcc", "g++"), ("clang", "clang++")):
                exe = shutil.which(compiler)
                if not exe:
                    raise RuntimeError("missing compiler: " + compiler)
                build = out / label
                run(out, receipt, label + "-version", [exe, "--version"], out)
                run(out, receipt, label + "-configure", ["cmake", "-S", str(root / "tests/unit"), "-B", str(build),
                    "-G", "Ninja", "-DCMAKE_CXX_COMPILER=" + exe, "-DLUMA_HOST_SANITIZERS=ON"], out)
                targets = [] if args.full else ["--target", *ROOT_TESTS]
                run(out, receipt, label + "-build", ["cmake", "--build", str(build), "--parallel", "2", *targets], out)
                select = [] if args.full else ["-R", "^(" + "|".join(ROOT_TESTS) + ")$"]
                run(out, receipt, label + "-discover", ["ctest", "--test-dir", str(build),
                    "--show-only=json-v1", *select], out)
                expected = [case["name"] for case in json.loads((out / (label + "-discover.log")).read_text())["tests"]]
                if not set(ROOT_TESTS).issubset(expected) or (not args.full and set(expected) != set(ROOT_TESTS)):
                    raise ValueError("required Root CTest registrations missing")
                run(out, receipt, label + "-ctest", ["ctest", "--test-dir", str(build), "--no-tests=error", "--output-on-failure",
                    "--verbose", "--timeout", "1800", "--output-junit", str(build / "ctest.xml"), *select], out)
                receipt[label + "_ctest_cases"] = verify_ctest_report(build / "ctest.xml", expected)
                receipt[label + "_ctest_sha256"] = hashlib.sha256((build / "ctest.xml").read_bytes()).hexdigest()
                receipt[label + "_compile_commands_sha256"] = hashlib.sha256((build / "compile_commands.json").read_bytes()).hexdigest()
                if verify(root, args.source_commit, args.source_tree) != entries:
                    raise ValueError("checkout changed during host execution")
            if args.full:
                for name in ("decision_consistency", "work_plan_consistency", "operational_contract_models"):
                    run(out, receipt, name, ["node", str(root / "tests/reference" / (name + ".js"))], root)
            if verify(root, args.source_commit, args.source_tree) != entries:
                raise ValueError("checkout changed during host execution")
            receipt["host"] = "PASS (selected host commands only)"
        return 0
    except (OSError, ValueError, RuntimeError, KeyError, TypeError, subprocess.SubprocessError, ET.ParseError) as exc:
        receipt["error"] = str(exc)
        print(f"Incomplete: {exc}", file=sys.stderr)
        return 1
    finally:
        (out / "receipt.json").write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n", encoding="utf-8")


if __name__ == "__main__":
    sys.exit(main())
