#!/usr/bin/env python3
"""Run host qualification from an exact clean Linux Git checkout.

Only local host configure/build/test commands; never install packages, invoke
ESP-IDF, run firmware, or claim product qualification. The output directory
must be new and outside the source checkout. All build outputs are retained.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import platform
import re
import shutil
import signal
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
import zipfile


class Rejected(ValueError):
    pass


def require(condition, reason):
    if not condition:
        raise Rejected(reason)


def git(source, *args):
    env = dict(os.environ, GIT_OPTIONAL_LOCKS="0")
    p = subprocess.run(["git", "-C", str(source), *args], capture_output=True,
                       timeout=60, check=False, env=env)
    require(p.returncode == 0, f"git {args[0]} failed: {p.stderr.decode(errors='replace')}")
    return p.stdout


def tree_rows(raw):
    """Read Git's NUL-delimited recursive tree (regular SHA-1 blobs only)."""
    rows = {}
    require(raw.endswith(b"\0"), "incomplete Git tree")
    for row in raw[:-1].split(b"\0"):
        try:
            meta, name = row.split(b"\t", 1)
            mode, typ, oid = meta.decode("ascii").split()
            name = name.decode("utf-8", errors="strict")
        except (ValueError, UnicodeError) as exc:
            raise Rejected("invalid Git tree record") from exc
        p = PurePosixPath(name)
        require(bool(name) and not p.is_absolute() and p.as_posix() == name and
                not any(part in (".", "..", ".git") for part in p.parts) and
                "\\" not in name and "\n" not in name and "\r" not in name,
                "unsafe tracked path")
        require(mode in ("100644", "100755") and typ == "blob" and
                re.fullmatch(r"[0-9a-f]{40}", oid) is not None,
                "nonregular or unsupported tracked object")
        require(name not in rows, "duplicate tracked path")
        rows[name] = (mode, oid)
    require(bool(rows), "empty Git tree")
    return rows


def checkout(source, expected):
    require(re.fullmatch(r"[0-9a-f]{40}", expected) is not None,
            "exact full SHA-1 commit required")
    require(Path(git(source, "rev-parse", "--show-toplevel").decode().strip()).resolve() == source,
            "not checkout root")
    require(git(source, "rev-parse", "HEAD").decode().strip() == expected,
            "source commit mismatch")
    require(not git(source, "status", "--porcelain=v1", "-z", "--untracked-files=all"),
            "source working tree not clean")
    rows = tree_rows(git(source, "ls-tree", "-r", "-z", expected))
    index = git(source, "ls-files", "-v", "-z").split(b"\0")[:-1]
    require(all(row.startswith(b"H ") for row in index) and
            {row[2:].decode("utf-8") for row in index} == set(rows),
            "masked or incomplete checkout")
    tree = git(source, "rev-parse", "HEAD^{tree}").decode().strip()
    return rows, tree


def copy_verified(source, dest, rows):
    for name, (mode, oid) in sorted(rows.items()):
        path = source / name
        require(path.is_file() and not path.is_symlink() and
                path.resolve().is_relative_to(source) and
                not any(p.is_symlink() for p in path.parents if p != source and p.is_relative_to(source)),
                "unsafe or missing tracked file: " + name)
        raw = path.read_bytes()
        got = hashlib.sha1(f"blob {len(raw)}\0".encode() + raw).hexdigest()
        require(oid == got, "tracked blob mismatch: " + name)
        if dest is not None:
            target = dest / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(raw)
            target.chmod(0o755 if mode == "100755" else 0o644)


def registry_names(payload):
    require(isinstance(payload, dict) and payload.get("kind") == "ctestInfo" and
            isinstance(payload.get("tests"), list), "invalid CTest registry")
    names = [row.get("name") for row in payload["tests"]]
    require(bool(names) and all(isinstance(n, str) and re.fullmatch(r"[A-Za-z0-9_.-]+", n)
                                for n in names), "invalid CTest test name")
    require(len(names) == len(set(names)), "duplicate CTest registration")
    return names


def group_names(names):
    groups = {"normal": [], "guard": [], "mutation": []}
    for name in names:
        group = "mutation" if "mutant" in name else "guard" if "guard" in name else "normal"
        groups[group].append(name)
    return groups


def junit_check(path, expected):
    try:
        tree = ET.parse(path)
    except (OSError, ET.ParseError) as exc:
        raise Rejected("missing or malformed CTest JUnit") from exc
    cases = tree.findall(".//testcase")
    names = [case.get("name") for case in cases]
    require(Counter(names) == Counter(expected), "JUnit test inventory mismatch")
    issues = []
    for case in cases:
        if any(case.find(tag) is not None for tag in ("failure", "error", "skipped")) or \
                case.get("status", "run").lower() not in ("run", "passed", "pass"):
            issues.append(case.get("name"))
    return {"expected": len(expected), "observed": len(cases),
            "passed": len(cases) - len(issues), "not_passed": issues}


def run(argv, cwd, env, log, timeout):
    """Bound the whole Linux process group, retain combined output."""
    start = time.monotonic()
    with log.open("wb") as stream:
        try:
            p = subprocess.Popen(argv, cwd=cwd, env=env, stdout=stream,
                                 stderr=subprocess.STDOUT, start_new_session=True)
        except OSError as exc:
            stream.write(str(exc).encode())
            return {"command": argv, "exit_code": None, "status": "ERROR",
                    "seconds": round(time.monotonic() - start, 3), "log": log.name}
        timed_out = False
        try:
            rc = p.wait(timeout=timeout)
        except (subprocess.TimeoutExpired, KeyboardInterrupt) as exc:
            timed_out = isinstance(exc, subprocess.TimeoutExpired)
            try:
                os.killpg(p.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            p.wait()
            if not timed_out:
                raise
            rc = p.returncode
    return {"command": argv, "exit_code": rc,
            "status": "TIMEOUT" if timed_out else "PASS" if rc == 0 else "FAIL",
            "seconds": round(time.monotonic() - start, 3), "log": log.name}


def environment():
    env = dict(os.environ)
    # Don't accidentally inherit ESP-IDF or previous compiler/sanitizer selection.
    for name in list(env):
        if name.startswith(("IDF_", "ESP_IDF_")) or name in (
                "CC", "CXX", "CFLAGS", "CXXFLAGS", "LDFLAGS", "CMAKE_TOOLCHAIN_FILE",
                "CMAKE_PREFIX_PATH", "CMAKE_BUILD_PARALLEL_LEVEL", "CTEST_PARALLEL_LEVEL",
                "ASAN_OPTIONS", "UBSAN_OPTIONS", "LSAN_OPTIONS", "CPATH", "CPLUS_INCLUDE_PATH"):
            env.pop(name)
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    env["LC_ALL"] = "C"
    return env


def host_suite(name, suite, source, work, evidence, compiler, tools, env, jobs, bound, test_timeout):
    label = f"{name}-{suite}"
    build = work / label
    result = {"compiler": compiler, "suite": suite, "steps": [], "groups": []}
    def step(stage, command):
        record = run(command, source, env, evidence / f"{label}-{stage}.log", bound)
        result["steps"].append(record)
        return record["status"] == "PASS"
    if not step("configure", [tools["cmake"], "-G", "Ninja", "-S", str(source / "tests" / suite),
                              "-B", str(build), f"-DCMAKE_CXX_COMPILER={compiler}",
                              "-DLUMA_HOST_SANITIZERS=ON", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]):
        result["status"] = "FAIL"
        return result
    if not step("build", [tools["cmake"], "--build", str(build), "--parallel", str(jobs)]):
        result["status"] = "FAIL"
        return result
    for filename in ("compile_commands.json", "CMakeCache.txt"):
        p = build / filename
        if p.is_file():
            shutil.copyfile(p, evidence / f"{label}-{filename}")
    if not step("registry", [tools["ctest"], "--test-dir", str(build), "--show-only=json-v1"]):
        result["status"] = "FAIL"
        return result
    try:
        tests = registry_names(json.loads((evidence / f"{label}-registry.log").read_text(encoding="utf-8")))
    except (Rejected, ValueError, OSError) as exc:
        result.update(status="FAIL", reason=str(exc))
        return result
    result["registered"] = tests
    for group, selected in group_names(tests).items():
        if not selected:
            continue
        junit = evidence / f"{label}-{group}.xml"
        regex = "^(" + "|".join(re.escape(n) for n in selected) + ")$"
        passed = step(group, [tools["ctest"], "--test-dir", str(build), "--output-on-failure",
                              "--output-junit", str(junit), "--no-tests=error", "-R", regex,
                              "--parallel", str(jobs), "--timeout", str(test_timeout)])
        item = {"group": group, "selected": selected, "status": "FAIL"}
        try:
            item["junit"] = junit_check(junit, selected)
            if passed and not item["junit"]["not_passed"]:
                item["status"] = "PASS"
        except Rejected as exc:
            item["reason"] = str(exc)
        result["groups"].append(item)
    selected_flat = [n for group in result["groups"] for n in group["selected"]]
    require(Counter(selected_flat) == Counter(tests), "internal registry coverage mismatch")
    result["status"] = "PASS" if all(g["status"] == "PASS" for g in result["groups"]) else "FAIL"
    return result


def evidence_zip(evidence, path):
    rows = []
    for p in sorted(evidence.iterdir()):
        if p.is_file():
            with p.open("rb") as stream:
                digest = hashlib.file_digest(stream, "sha256").hexdigest()
            rows.append(f"{digest}  {p.name}\n")
    (evidence / "SHA256SUMS").write_text("".join(rows), encoding="utf-8", newline="\n")
    with zipfile.ZipFile(path, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for p in sorted(evidence.iterdir()):
            require(p.is_file() and not p.is_symlink(), "unexpected evidence directory entry")
            z.write(p, p.name)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source-commit", required=True)
    p.add_argument("--output", type=Path, required=True, help="new directory outside checkout")
    p.add_argument("--jobs", type=int, default=3)
    p.add_argument("--phase-timeout", type=int, default=7200, help="seconds per subprocess")
    p.add_argument("--test-timeout", type=int, default=900, help="seconds per CTest test")
    p.add_argument("--gcc-only", action="store_true", help="explicitly omit optional Clang")
    args = p.parse_args(argv)
    try:
        require(sys.platform == "linux", "Linux host environment required")
        require(1 <= args.jobs <= 16 and 10 <= args.phase_timeout <= 14400 and
                10 <= args.test_timeout <= args.phase_timeout, "invalid execution bounds")
        source = Path(__file__).resolve().parents[1]
        rows, tree = checkout(source, args.source_commit)
        out = args.output.resolve()
        require(not out.exists() and not out.is_relative_to(source) and out.parent.is_dir(),
                "output must be new and outside checkout")
        out.mkdir()
        snapshot = out / "source"
        snapshot.mkdir()
        evidence = out / "evidence"
        evidence.mkdir()
        copy_verified(source, snapshot, rows)
        env = environment()
        tools = {name: shutil.which(name) for name in ("cmake", "ctest", "ninja", "g++", "clang++")}
        receipt = {"schema": 1, "kind": "host-qualification-only", "commit": args.source_commit,
                   "tree": tree, "tracked_files": len(rows), "tools": tools, "runs": [],
                   "native": "NOT RUN", "physical": "NOT RUN", "product": "NOT RUN",
                   "flash_authorized": False, "sanitizers_requested": True}
        required_missing = [name for name in ("cmake", "ctest", "ninja", "g++") if tools[name] is None]
        if required_missing:
            receipt["reason"] = "required host tools missing: " + ", ".join(required_missing)
        else:
            for name, tool in (("gcc", "g++"), ("clang", "clang++")):
                if tools[tool] is None or (name == "clang" and args.gcc_only):
                    receipt[name] = "NOT RUN"
                    continue
                version = run([tools[tool], "--version"], snapshot, env,
                              evidence / f"{name}-version.log", min(60, args.phase_timeout))
                receipt[name + "_version"] = version
                if version["status"] != "PASS":
                    receipt[name] = "FAIL"
                    continue
                machine_log = evidence / f"{name}-machine.log"
                machine = run([tools[tool], "-dumpmachine"], snapshot, env,
                              machine_log, min(60, args.phase_timeout))
                receipt[name + "_machine"] = machine
                target = machine_log.read_text(encoding="utf-8", errors="replace").strip()
                if machine["status"] != "PASS" or not target.startswith(platform.machine() + "-") or \
                        "linux" not in target:
                    receipt[name] = "FAIL"
                    continue
                compiler = str(Path(tools[tool]).absolute())
                for suite in ("unit", "qualification"):
                    receipt["runs"].append(host_suite(name, suite, snapshot, out, evidence, compiler,
                                                      tools, env, args.jobs, args.phase_timeout,
                                                      args.test_timeout))
                receipt[name] = "PASS" if all(r["status"] == "PASS" for r in receipt["runs"]
                                               if r["compiler"] == compiler) else "FAIL"
        # Confirm the exact original checkout and copied tracked inputs are unchanged.
        try:
            rows_after, tree_after = checkout(source, args.source_commit)
            require(rows_after == rows and tree_after == tree, "source changed during host qualification")
            copy_verified(source, None, rows)
            copy_verified(snapshot, None, rows)
            receipt["source_unchanged"] = True
        except (Rejected, OSError, subprocess.SubprocessError, ValueError) as exc:
            receipt["source_unchanged"] = False
            receipt["source_verification_error"] = str(exc)
        receipt["status"] = "PASS" if receipt["source_unchanged"] and receipt.get("gcc") == "PASS" and receipt.get("clang") in (
            "PASS", "NOT RUN") else "FAIL"
        (evidence / "host_qualification.json").write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n",
                                                           encoding="utf-8")
        archive = out / "host-evidence.zip"
        evidence_zip(evidence, archive)
        print(json.dumps({"status": receipt["status"], "gcc": receipt.get("gcc", "NOT RUN"),
                          "clang": receipt.get("clang", "NOT RUN"), "archive": str(archive)}, indent=2))
        return 0 if receipt["status"] == "PASS" else 1
    except (Rejected, OSError, subprocess.SubprocessError, ValueError) as exc:
        print(f"host qualification rejected: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
