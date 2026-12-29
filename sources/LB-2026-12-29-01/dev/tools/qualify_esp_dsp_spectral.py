#!/usr/bin/env python3
"""Isolated real-input ESP-DSP ANSI spectral parity on GNU Linux x86_64 only."""
import argparse
import json
import math
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from build_qualification import verify_checkout, git_text
from audit_qualification import Rejected, require, read_local, sha, git_blob
from qualify_esp_dsp import vendor_identity, ANSI, COMMON
from qualify_esp_dsp_host import (ROOT, SHIMS, BASE, paths, pinned_headers, environment,
                                  run, compiler, observe_dependencies)

HARNESS = "qualification/esp-dsp-host/host_spectral_parity.cpp"
TOOL = "tools/qualify_esp_dsp_spectral.py"
KIND = "esp-dsp-host-ansi-spectral-research"
NAMES = ("zero", "dc", "impulse", "bass", "mid", "treble", "nyquist", "multitone",
         "off_bin", "seeded_a", "seeded_b", "seeded_c")
PEAKS = (0, 0, 178, 7501, 8000, 8000, 8000, 9412, 6307, 15951, 16590, 15710)
ENVELOPE, COMPONENT_LIMIT, ENERGY_ABS, ENERGY_REL = 8192, 5, 200000, 0.02
CONTRACTS = "firmware/components/contracts/include/"
AUDIO = "firmware/components/audio_dsp/include/"
HEADERS = (CONTRACTS + "luma/contracts/audio_block.hpp", CONTRACTS + "luma/contracts/result.hpp",
           AUDIO + "luma/audio_dsp/stream_window.hpp", AUDIO + "luma/audio_dsp/reference_fft.hpp")
FIRST = (TOOL, HARNESS, *HEADERS, "tools/qualify_esp_dsp_host.py", "tools/qualify_esp_dsp.py",
         "tools/build_qualification.py", "tools/audit_qualification.py",
         "tools/architecture_guard/native_symbols.py", "tools/architecture_guard/native_dependencies.py")


def source_observations(source):
    report = {}
    for rel in FIRST:
        raw = read_local(source, rel, 1024 * 1024)
        blob = git_text(source, "rev-parse", "HEAD:" + rel)
        require(git_blob(raw) == blob, "first-party input mismatch: " + rel)
        report[rel] = {"git_blob": blob, "sha256": sha(raw)}
    return report


def parse_result(stdout):
    def unique(pairs):
        parsed = {}
        for key, value in pairs:
            require(key not in parsed, "duplicate spectral receipt key")
            parsed[key] = value
        return parsed

    def bad_constant(value):
        raise Rejected("nonfinite JSON constant: " + value)

    def number(value, bound=None):
        return (type(value) in (int, float) and 0 <= value <= (bound if bound is not None else 2**63)
                and math.isfinite(value))

    def exact_int(value, expected):
        return type(value) is int and value == expected

    body = json.loads(stdout, object_pairs_hook=unique, parse_constant=bad_constant)
    profile = {"schema": 1, "n": 512, "max_input_component": ENVELOPE,
               "tolerance_lsb": COMPONENT_LIMIT, "energy_abs_q30": ENERGY_ABS, "admitted": 8,
               "rejected": 4, "compared_bins": 4096, "vendor_calls": 24}
    flags = ("hann_and_preprocessing", "canaries", "independent_bit_reversal", "endpoint_and_complex_rejects")
    require(isinstance(body, dict) and set(body) == set(profile) | set(flags) | {"energy_relative", "status", "vectors"}
            and all(exact_int(body.get(k), v) for k, v in profile.items()) and body["energy_relative"] == ENERGY_REL
            and all(body.get(k) is True for k in flags) and body.get("status") == "PASS", "spectral receipt profile")
    vectors = body["vectors"]
    require(isinstance(vectors, list) and len(vectors) == len(NAMES), "spectral vector count")
    common = {"name", "preprocessed_peak", "admitted", "vendor_calls", "terminal"}
    admitted_fields = {"bins", "max_error_lsb", "reference_max_error_lsb", "max_energy_error_q30",
                       "max_energy_tolerance_fraction", "reference_max_energy_error_q30",
                       "reference_max_energy_tolerance_fraction", "output_fnv1a64", "repeat_equal", "endpoints",
                       "oracle_energy_q30", "energy_q30", "reference_energy_q30"}
    for name, peak, row in zip(NAMES, PEAKS, vectors):
        admitted = peak <= ENVELOPE
        require(isinstance(row, dict) and set(row) == (common | admitted_fields if admitted else common)
                and row.get("name") == name and exact_int(row.get("preprocessed_peak"), peak)
                and row.get("admitted") is admitted and exact_int(row.get("vendor_calls"), 3 if admitted else 0)
                and row.get("terminal") is True, "spectral vector identity and pre-vendor envelope")
        if not admitted:
            continue
        require(exact_int(row["bins"], 512) and all(row[k] is True for k in ("repeat_equal", "endpoints"))
                and isinstance(row["output_fnv1a64"], str) and re.fullmatch(r"[0-9a-f]{16}", row["output_fnv1a64"])
                and all(number(row[k], COMPONENT_LIMIT) for k in ("max_error_lsb", "reference_max_error_lsb")),
                "spectral component, ordering or endpoint bound")
        oracle = row["oracle_energy_q30"]
        require(isinstance(oracle, list) and len(oracle) == 4 and all(number(x, 2**40) for x in oracle),
                "spectral independent energy oracle")
        for prefix in ("", "reference_"):
            energy = row[prefix + "energy_q30"]
            require(isinstance(energy, list) and len(energy) == 4 and
                    all(type(x) is int and 0 <= x <= 2**40 for x in energy), "spectral energy shape")
            errors = [abs(x - y) for x, y in zip(energy, oracle)]
            fractions = [err / max(ENERGY_ABS, y * ENERGY_REL) for err, y in zip(errors, oracle)]
            worst = row[prefix + "max_energy_error_q30"]
            fraction = row[prefix + "max_energy_tolerance_fraction"]
            require(number(worst) and number(fraction, 1) and max(fractions) <= 1 and
                    math.isclose(worst, max(errors), rel_tol=1e-11, abs_tol=1e-8) and
                    math.isclose(fraction, max(fractions), rel_tol=1e-11, abs_tol=1e-11),
                    "spectral energy gate/aggregate mismatch")
        e = row["energy_q30"]
        if name in ("zero", "dc"):
            require(e[3] == 0, "silent/DC nonzero energy")
        if name in ("bass", "mid", "treble"):
            dominant = ("bass", "mid", "treble").index(name)
            require(all(e[dominant] > 10 * e[j] for j in range(3) if j != dominant), "wrong dominant band")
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
    with tempfile.TemporaryDirectory(prefix="luma-host-spectral-", dir=out.parent) as tmp:
        work = Path(tmp).resolve()
        shim = work / "shim"
        shim.mkdir()
        for name, contents in SHIMS.items():
            (shim / name).write_bytes(contents)
        cc, c_id = compiler(cc_name, work, env, steps)
        cxx, cxx_id = compiler(cxx_name, work, env, steps)
        require(c_id["full_version"] == cxx_id["full_version"] and c_id["target"] == cxx_id["target"],
                "paired host GCC/G++ toolchain required")
        inc = ["-I", str(shim), "-I", str(dsp / "modules/common/include"), "-I", str(dsp / "modules/fft/include"),
               "-I", str(source / CONTRACTS), "-I", str(source / AUDIO)]
        units = (
            ("ansi", cc, dsp / ANSI, ["-std=gnu11", "-D_esp_dsp_H_"],
             ["vendor/" + ANSI, "vendor/modules/common/include/dsp_tests.h", "vendor/modules/common/include/dsp_types.h",
              "vendor/modules/fft/include/dsps_fft2r.h", "shim/sdkconfig.h", "shim/esp_idf_version.h", "shim/esp_attr.h"]),
            ("common", cxx, dsp / COMMON, ["-std=c++20", "-fno-exceptions", "-fno-rtti"],
             ["vendor/" + COMMON, "vendor/modules/common/include/dsp_common.h"]),
            ("harness", cxx, source / HARNESS, ["-std=c++20", "-fno-exceptions", "-fno-rtti"],
             ["source/" + p for p in (HARNESS, *HEADERS)] + ["vendor/modules/fft/include/dsps_fft2r.h"]),
        )
        dependencies, dependency_occurrences, outputs, objects = {}, {}, {}, []
        for name, comp, src, flags, expected in units:
            obj, dep = work / (name + ".o"), work / (name + ".d")
            run([comp, *BASE, *flags, *inc, "-MMD", "-MF", dep, "-c", src, "-o", obj], work, env, steps)
            dependency_occurrences[name] = {}
            dependencies[name] = observe_dependencies(dep, expected, source, dsp, shim, vendor_files, first,
                                                      dependency_occurrences[name])
            outputs[obj.name] = sha(obj.read_bytes())
            outputs[dep.name] = sha(dep.read_bytes())
            objects.append(obj)
        executable = work / "host_spectral_parity_not_product"
        run([cxx, *BASE, "-no-pie", "-Wl,--gc-sections", *objects, "-lm", "-o", executable], work, env, steps)
        outputs[executable.name] = sha(executable.read_bytes())
        stdout, stderr = run([executable], work, env, steps, timeout=120)
        require(not stderr, "unexpected spectral execution stderr (including sanitizer findings)")
        body = parse_result(stdout)
        require(verify_checkout(source, identity["commit"]) == identity and source_observations(source) == first and
                vendor_identity(dsp) == vendor and pinned_headers(dsp) == headers, "input identity changed during research")
        report = {"schema": 1, "kind": KIND, "status": "PASS", "source_checkout": identity, "dsp_checkout": vendor,
                  "first_party_inputs": first, "vendor_headers": headers, "checkout_unchanged": True,
                  "host": {"system": platform.system(), "machine": platform.machine(), "python": platform.python_version(),
                           "c": c_id, "cxx": cxx_id},
                  "host_shim_sha256": {name: sha(value) for name, value in SHIMS.items()},
                  "unused_vendor_test_umbrella_guard": "_esp_dsp_H_ defined only on ANSI C",
                  "non_system_compiler_dependencies": dependencies, "steps": steps,
                  "non_system_dependency_occurrences": dependency_occurrences, "outputs_sha256": outputs,
                  "harness_result": body, "actual_backend_execution": "HOST_ANSI_ONLY", "sanitizers": ["address", "undefined"],
                  "leak_detection_enabled": True, "physical": "NOT_RUN", "hardware_performance": "NOT_RUN", "ae32_execution": "NOT_RUN",
                  "product_composition": "NOT_RUN", "license_release_approval": "NOT_RUN", "sdk_config_native_abi": "NOT_RUN",
                  "flash_authorized": False, "network_used": False,
                  "limitations": ["Synthetic 12-vector real-input test; 8 admitted after preprocessor, 4 explicitly rejected without vendor execution.",
                                  "No full-Q15/noise/general overflow, OOM, native ABI or AE32 proof; do not select this host-only adapter for production.",
                                  "Uses the existing 5 LSB and max(200000 Q30, 2%) numerical gates; not the prior 24 LSB complex research limit.",
                                  "Scope limited to first-party N512/H256 window and energy contracts plus actual pinned ANSI host transform.",
                                  "Synthetic energy aggregates and output digest only, no captured PCM or credentials; system toolchain is host TCB."]}
        raw = (json.dumps(report, indent=2, sort_keys=True, allow_nan=False) + "\n").encode("utf-8")
        staging = work / "receipt.json"
        staging.write_bytes(raw)
        os.link(staging, out)
    print("ESP-DSP host ANSI spectral research PASS (no ESP32 or product execution)")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source-root", required=True, type=Path)
    p.add_argument("--source-commit", required=True)
    p.add_argument("--esp-dsp", required=True, type=Path)
    p.add_argument("--output", required=True, type=Path)
    p.add_argument("--cc", default="gcc")
    p.add_argument("--cxx", default="g++")
    args = p.parse_args()
    try:
        require(args.output.is_absolute() and not args.output.is_symlink(), "absolute non-symlink output required")
        qualification(args.source_root.resolve(strict=True), args.source_commit, args.esp_dsp.resolve(strict=True),
                      args.output.resolve(), args.cc, args.cxx)
    except (OSError, ValueError, Rejected, subprocess.SubprocessError) as exc:
        print("ESP-DSP host ANSI spectral research rejected:", exc, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
