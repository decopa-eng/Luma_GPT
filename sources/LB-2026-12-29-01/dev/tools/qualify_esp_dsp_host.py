#!/usr/bin/env python3
"""Opt-in Linux x86_64 host ANSI numeric research; no SDK/network/target execution."""
import argparse
import base64
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from build_qualification import verify_checkout, git_text
from audit_qualification import Rejected, require, read_local, sha, git_blob
from qualify_esp_dsp import vendor_identity, ANSI, COMMON, DSP_COMMIT, DSP_TREE

ROOT = Path(__file__).resolve().parent.parent
HARNESS = "qualification/esp-dsp-host/host_ansi.cpp"
TOOL = "tools/qualify_esp_dsp_host.py"
KIND = "esp-dsp-host-ansi-numeric-research"
NAMES = ("zero", "dc_complex", "impulse_origin", "impulse_shifted", "bin_complex",
         "bin_real", "off_bin", "alternating", "low_level", "seeded_complex")
MAX_LOG = 2 * 1024 * 1024
MAX_DEPFILE = 128 * 1024
HEADER_BLOBS = {
    "modules/fft/include/dsps_fft2r.h": "e2e650de6cbc8518a7bfdb83ff0266e0a0776516",
    "modules/fft/include/dsps_fft2r_platform.h": "2eca03fcf4fa8bdf58d6d3fa3d6428f1e1820b59",
    "modules/fft/include/dsps_fft_tables.h": "22d3ee643ae7047af4f2525316e1378018975b9b",
    "modules/common/include/dsp_common.h": "41270923f123b7be7c57c7949488252b8e4e9975",
    "modules/common/include/dsp_err.h": "4268eaaeefb582e3db8cfd8dea17e8ecfd264aa3",
    "modules/common/include/dsp_err_codes.h": "b86e2914e0e9c0e5860d5553a23fdf9e88298c7c",
    "modules/common/include/dsp_types.h": "bd03e2c4ce82f769f7cd81d03d17cd9c3bb5aebc",
    "modules/common/include/dsp_tests.h": "042ca87685e236935d31c4aa88bff4289b85194f",
    "modules/common/include/esp_dsp.h": "2fa457d87efb2cf5b37b3b06db0dc71f52c8ed6d",
}
# No algorithm, table generator, error codes or vendor API declarations are
# shimmed. The ANSI source includes dsp_tests.h for the IDF memalign version
# conditional; its unused test umbrella esp_dsp.h is opened but its include
# guard is predefined only for that source to avoid unrelated DSP modules.
# These are host substitutes, not resolved ESP-IDF configuration or ABI proof.
SHIMS = {
    "sdkconfig.h": b"#pragma once\n#define CONFIG_DSP_MAX_FFT_SIZE 512\n",
    "esp_err.h": b"#pragma once\ntypedef int esp_err_t;\n#define ESP_OK 0\n",
    "esp_idf_version.h": (
        b"#pragma once\n#define ESP_IDF_VERSION_VAL(a,b,c) (((a)<<16)|((b)<<8)|(c))\n"
        b"#define ESP_IDF_VERSION ESP_IDF_VERSION_VAL(6,1,1)\n"),
    "esp_attr.h": b"#pragma once\n",  # included by ANSI C; no attributes used there
}
BASE = ("-O1", "-g", "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections",
        "-fno-pie", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
        "-fno-omit-frame-pointer")


def separate(a, b):
    return not a.is_relative_to(b) and not b.is_relative_to(a)


def paths(source, dsp, out):
    require(source == ROOT and source.is_dir(), "run the tool from its exact source checkout")
    require(dsp.name == "esp-dsp" and dsp.is_dir() and separate(source, dsp),
            "existing separate esp-dsp checkout required")
    require(out.is_absolute() and out.suffix == ".json" and out.parent.is_dir() and
            not os.path.lexists(out) and all(separate(out, p) for p in (source, dsp)),
            "fresh absolute JSON output outside source trees required")


def pinned_headers(dsp):
    pinned = {}
    for rel, blob in HEADER_BLOBS.items():
        raw = read_local(dsp, rel, 1024 * 1024)
        require(git_blob(raw) == blob, "pinned vendor header mismatch: " + rel)
        pinned[rel] = {"git_blob": blob, "sha256": sha(raw)}
    return pinned


def source_observations(source):
    report = {}
    for rel in (TOOL, HARNESS):
        raw = read_local(source, rel, 1024 * 1024)
        blob = git_text(source, "rev-parse", "HEAD:" + rel)
        require(git_blob(raw) == blob, "first-party file mismatch: " + rel)
        report[rel] = {"git_blob": blob, "sha256": sha(raw)}
    return report


def environment():
    # Don't accept compiler/header/library injection via ambient SDK flags or
    # preload settings. Compiler, binutils, system headers/libs remain host TCB.
    return {
        "PATH": os.environ.get("PATH", os.defpath), "LANG": "C", "LC_ALL": "C", "TZ": "UTC",
        "ASAN_OPTIONS": "detect_leaks=1:halt_on_error=1",
        "UBSAN_OPTIONS": "halt_on_error=1:print_stacktrace=1",
    }


def run(argv, cwd, env, steps, *, timeout=120):
    argv = [str(x) for x in argv]
    print("host ANSI:", shlex.join(argv), flush=True)
    proc = subprocess.run(argv, cwd=cwd, env=env, capture_output=True, timeout=timeout, check=False)
    require(len(proc.stdout) <= MAX_LOG and len(proc.stderr) <= MAX_LOG, "host command output too large")
    stdout, stderr = proc.stdout.decode("utf-8", errors="strict"), proc.stderr.decode("utf-8", errors="strict")
    if stdout:
        print(stdout, end="" if stdout.endswith("\n") else "\n", flush=True)
    if stderr:
        print(stderr, end="" if stderr.endswith("\n") else "\n", file=sys.stderr, flush=True)
    require(proc.returncode == 0, "host command failed: " + argv[0])
    steps.append({"argv": argv, "returncode": proc.returncode,
                  "stdout_sha256": sha(proc.stdout), "stderr_sha256": sha(proc.stderr)})
    return stdout, stderr


def compiler(name, cwd, env, steps):
    resolved = shutil.which(name, path=env["PATH"])
    require(resolved is not None, "existing host GNU compiler required: " + name)
    exe = Path(resolved).resolve(strict=True)
    require(exe.is_file(), "compiler executable required")
    version, _ = run([exe, "--version"], cwd, env, steps)
    target, _ = run([exe, "-dumpmachine"], cwd, env, steps)
    full, _ = run([exe, "-dumpfullversion"], cwd, env, steps)
    require("Free Software Foundation" in version and re.fullmatch(r"x86_64(?:-[\w.]+)*-linux-gnu", target.strip()) and
            re.fullmatch(r"\d+(?:\.\d+){1,2}", full.strip()), "GNU Linux x86_64 compiler profile required")
    with exe.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    return exe, {"path": str(exe), "sha256": digest, "version": version.strip(),
                 "target": target.strip(), "full_version": full.strip()}


def dep_paths(raw):
    # GCC -MMD -MF, one rule (no -MP); continuation lines and escaped spaces
    # supported. Reject unusual Make escaping rather than letting a path vanish.
    require(not any(x in raw for x in ("\x00", "$", "#", "'", '"')), "unsupported dependency syntax")
    flattened = raw.replace("\\\n", " ").replace("\\\r\n", " ")
    require(": " in flattened and len(flattened.splitlines()) == 1, "one compiler dependency rule required")
    _, value = flattened.split(": ", 1)
    # Do not use shell quoting semantics for Make prerequisites. Only the
    # GCC escaped-space/tab forms are supported after folding continuations.
    require(not re.search(r"\\(?![ \t])", value), "unsupported dependency escape")
    deps = shlex.split(value)
    require(deps, "empty compiler dependencies")
    # GCC may repeat a prerequisite. The dependency graph is a set, but
    # retain occurrences here so every path is validated/hashes checked.
    # The original .d is also hashed unchanged in the receipt.
    return [Path(x) for x in deps]


def observe_dependencies(dep, expected, source, dsp, shim, vendor, first, counts=None):
    observed = {}
    # Capture the exact bounded compiler output before parsing, including
    # failures. These are build diagnostics, not independently replayed facts.
    with dep.open("rb") as f:
        raw_dep = f.read(MAX_DEPFILE + 1)
    require(len(raw_dep) <= MAX_DEPFILE, "compiler dependency file exceeds evidence bound")
    evidence = {"file": dep.name, "bytes": len(raw_dep), "sha256": sha(raw_dep)}
    try:
        raw_text = raw_dep.decode("utf-8", errors="strict")
        evidence.update(encoding="utf-8", contents=raw_text)
    except UnicodeDecodeError:
        evidence.update(encoding="base64", contents=base64.b64encode(raw_dep).decode("ascii"))
        print("host ANSI depfile:", json.dumps(evidence, ensure_ascii=True), flush=True)
        raise Rejected("compiler dependency file is not UTF-8") from None
    print("host ANSI depfile:", json.dumps(evidence, ensure_ascii=True), flush=True)
    paths = dep_paths(raw_text)
    occurrences = {}
    print(f"host ANSI dependencies {dep.name}: {len(paths)} prerequisite occurrences, "
          f"{len(set(paths))} unique parsed paths", flush=True)
    for path in paths:
        require(path.is_absolute() and path == path.resolve(strict=True) and path.is_file(),
                "compiler dependency must be a real absolute file")
        if path.is_relative_to(dsp):
            rel = path.relative_to(dsp).as_posix()
            require(rel in vendor, "unexpected vendor dependency: " + rel)
            raw = read_local(dsp, rel, 1024 * 1024)
            require(sha(raw) == vendor[rel]["sha256"], "vendor dependency mutated: " + rel)
            key, digest = "vendor/" + rel, sha(raw)
        elif path.is_relative_to(shim):
            rel = path.relative_to(shim).as_posix()
            require(rel in SHIMS and path.read_bytes() == SHIMS[rel], "unknown or altered host shim")
            key, digest = "shim/" + rel, sha(SHIMS[rel])
        elif path.is_relative_to(source):
            rel = path.relative_to(source).as_posix()
            require(rel in first and sha(read_local(source, rel, 1024 * 1024)) == first[rel]["sha256"],
                    "unknown or altered first-party dependency")
            key, digest = "source/" + rel, first[rel]["sha256"]
        else:
            raise Rejected("unexpected non-system dependency: " + str(path))
        require(key not in observed or observed[key] == digest,
                "compiler dependency changed between occurrences: " + key)
        observed[key] = digest
        occurrences[key] = occurrences.get(key, 0) + 1
    require(set(expected) <= observed.keys(), "missing required compiler dependency")
    if counts is not None:
        counts.update(occurrences)
    return observed


def parse_result(stdout):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, "duplicate result key")
            result[key] = value
        return result
    def reject_constant(value):
        raise Rejected("nonfinite JSON constant: " + value)
    body = json.loads(stdout, object_pairs_hook=unique, parse_constant=reject_constant)
    require(isinstance(body, dict) and body.get("schema") == 1 and body.get("n") == 512 and
            body.get("max_input_component") == 8192 and body.get("tolerance_lsb") == 24 and
            body.get("status") == "PASS", "host result profile")
    vectors = body.get("vectors")
    require(isinstance(vectors, list) and len(vectors) == len(NAMES), "host result vector count")
    for name, vector in zip(NAMES, vectors):
        require(isinstance(vector, dict) and vector.get("name") == name and
                vector.get("repeat_equal") is True and
                isinstance(vector.get("output_fnv1a64"), str) and
                re.fullmatch(r"[0-9a-f]{16}", vector["output_fnv1a64"]), "host vector identity")
        error = vector.get("max_error_lsb")
        require(type(error) in (float, int) and math.isfinite(error) and 0 <= error <= 24,
                "host vector numerical bound")
    require(body.get("caller_owned") == {"memalign_calls": 0, "free_calls": 0,
            "repeat_init_retains_table": True, "deinit_retains_pointer_and_size": True} and
            body.get("vendor_owned") == {"memalign_calls": 1, "free_calls": 1,
            "allocated_bytes": 1024, "alignment": 16} and
            all(body.get(k) is True for k in ("invalid_length_and_uninitialized", "canaries",
                                             "independent_bit_reversal")), "host lifecycle observation")
    require(set(body) == {"schema", "n", "max_input_component", "tolerance_lsb", "vectors",
                          "caller_owned", "vendor_owned", "invalid_length_and_uninitialized", "canaries",
                          "independent_bit_reversal", "status"}, "unexpected host result fields")
    return body


def qualification(source, source_commit, dsp, out, cc_name, cxx_name):
    paths(source, dsp, out)
    require(platform.system() == "Linux" and platform.machine() == "x86_64", "Linux x86_64 host only")
    identity = verify_checkout(source, source_commit)
    vendor = vendor_identity(dsp)
    headers = pinned_headers(dsp)
    first = source_observations(source)
    vendor_files = {**vendor["selected_inputs"], **headers}
    env, steps = environment(), []
    with tempfile.TemporaryDirectory(prefix="luma-host-ansi-", dir=out.parent) as tmp:
        work = Path(tmp).resolve()
        shim = work / "shim"
        shim.mkdir()
        for name, content in SHIMS.items():
            (shim / name).write_bytes(content)
        cc, c_id = compiler(cc_name, work, env, steps)
        cxx, cxx_id = compiler(cxx_name, work, env, steps)
        require(c_id["full_version"] == cxx_id["full_version"] and c_id["target"] == cxx_id["target"],
                "paired host GCC/G++ toolchain required")
        include = ["-I", str(shim), "-I", str(dsp / "modules/common/include"),
                   "-I", str(dsp / "modules/fft/include")]
        units = (
            ("ansi", cc, dsp / ANSI, ["-std=gnu11", "-D_esp_dsp_H_"],
             ["vendor/" + ANSI, "vendor/modules/common/include/dsp_tests.h",
              "vendor/modules/common/include/dsp_types.h", "vendor/modules/fft/include/dsps_fft2r.h",
              "shim/sdkconfig.h", "shim/esp_idf_version.h", "shim/esp_attr.h"]),
            ("common", cxx, dsp / COMMON, ["-std=c++20", "-fno-exceptions", "-fno-rtti"],
             ["vendor/" + COMMON, "vendor/modules/common/include/dsp_common.h"]),
            ("harness", cxx, source / HARNESS, ["-std=c++20", "-fno-exceptions", "-fno-rtti"],
             ["source/" + HARNESS, "vendor/modules/fft/include/dsps_fft2r.h"]),
        )
        dependencies, dependency_occurrences, outputs, objects = {}, {}, {}, []
        for name, comp, src, flags, expected in units:
            obj, dep = work / (name + ".o"), work / (name + ".d")
            run([comp, *BASE, *flags, *include, "-MMD", "-MF", dep, "-c", src, "-o", obj],
                work, env, steps)
            dependency_occurrences[name] = {}
            dependencies[name] = observe_dependencies(dep, expected, source, dsp, shim, vendor_files, first,
                                                      dependency_occurrences[name])
            outputs[name + ".o"] = sha(obj.read_bytes())
            outputs[name + ".d"] = sha(dep.read_bytes())
            objects.append(obj)
        executable = work / "host_ansi_not_product"
        run([cxx, *BASE, "-no-pie", "-Wl,--gc-sections,--wrap=memalign,--wrap=free",
             *objects, "-lm", "-o", executable], work, env, steps)
        outputs[executable.name] = sha(executable.read_bytes())
        stdout, stderr = run([executable], work, env, steps, timeout=120)
        require(not stderr, "unexpected host execution stderr (including sanitizer findings)")
        result = parse_result(stdout)
        # Bind the post-run source and vendor identities as well.
        require(verify_checkout(source, identity["commit"]) == identity and
                source_observations(source) == first and vendor_identity(dsp) == vendor and
                pinned_headers(dsp) == headers, "input identity changed during research")
        report = {
            "schema": 1, "kind": KIND, "status": "PASS",
            "source_checkout": identity, "dsp_checkout": vendor,
            "first_party_inputs": first, "vendor_headers": headers,
            "host": {"system": platform.system(), "machine": platform.machine(),
                     "python": platform.python_version(), "c": c_id, "cxx": cxx_id},
            "host_shim_sha256": {name: sha(value) for name, value in SHIMS.items()},
            "unused_vendor_test_umbrella_guard": "_esp_dsp_H_ defined only on ANSI C",
            "non_system_compiler_dependencies": dependencies, "steps": steps,
            "non_system_dependency_occurrences": dependency_occurrences,
            "outputs_sha256": outputs, "harness_result": result,
            "actual_backend_execution": "HOST_ANSI_ONLY", "sanitizers": ["address", "undefined"],
            "physical": "NOT_RUN", "hardware_performance": "NOT_RUN", "ae32_execution": "NOT_RUN",
            "product_composition": "NOT_RUN", "license_release_approval": "NOT_RUN",
            "sdk_config_native_abi": "NOT_RUN", "flash_authorized": False, "network_used": False,
            "limitations": [
                "Bounded component inputs <=8192; excludes full-Q15 behavior, overflow limits and OOM.",
                "24 LSB DFT/N tolerance is a predeclared research threshold, not a product numerical gate.",
                "Host little-endian GNU, -fno-strict-aliasing; no claim for target ABI, compiler flags or AE32.",
                "Linker-wrapped memalign/free counts are not comprehensive host or native heap telemetry.",
                "System toolchain/headers/libs are host trust inputs; non-system dependencies are hashed.",
                "Only isolated ANSI vendor C and power-of-two C++ runtime exercised; no product integration.",
            ],
        }
        raw = (json.dumps(report, indent=2, sort_keys=True, allow_nan=False) + "\n").encode("utf-8")
        staging = work / "receipt.json"
        staging.write_bytes(raw)
        os.link(staging, out)  # exclusive publication: no overwrite
    print("ESP-DSP host ANSI numeric research PASS (no ESP32 or product execution)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", required=True, type=Path)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--esp-dsp", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--cc", default="gcc")
    parser.add_argument("--cxx", default="g++")
    args = parser.parse_args()
    try:
        require(args.output.is_absolute() and not args.output.is_symlink(), "absolute non-symlink output required")
        qualification(args.source_root.resolve(strict=True), args.source_commit, args.esp_dsp.resolve(strict=True),
                      args.output.resolve(), args.cc, args.cxx)
    except (OSError, ValueError, Rejected, subprocess.SubprocessError) as exc:
        print("ESP-DSP host ANSI research rejected:", exc, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
