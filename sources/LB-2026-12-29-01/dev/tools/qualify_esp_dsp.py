#!/usr/bin/env python3
"""Compile/link an isolated ESP-DSP qualification witness; never run or flash it."""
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
from build_qualification import CANDIDATE, ROOT, verify_checkout, git_text
from audit_qualification import (Rejected, require, read_local, sha, git_blob, strict_json,
                                 config_values, expand_sdk_response, verify_elf,
                                 verify_image, verify_partitions)
sys.path.insert(0, str(ROOT / "tools/architecture_guard"))
from native_symbols import NativeELF


DSP_COMMIT = "a53a0756833c045311ea1d79a2badf495cdfde4c"
DSP_TREE = "f68540c0dfc7b312e8b750b3e1916b7634e6268a"
DSP_TAG_OBJECT = "7a0f3edf86dd530f7a7f42a4b54eb04a0cd57384"
SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
PROJECT = "luma_esp_dsp_qualification_not_product"
PROJECT_PATH = "qualification/esp-dsp"
MAIN_SOURCE = PROJECT_PATH + "/main/dsp_qualification.cpp"
ANSI = "modules/fft/fixed/dsps_fft2r_sc16_ansi.c"
AE32 = "modules/fft/fixed/dsps_fft2r_sc16_ae32.S"
COMMON = "modules/common/misc/dsps_pwroftwo.cpp"
VENDOR_BLOBS = {
    "CMakeLists.txt": "2d92189d4dacb668637c3d186d05b84e333ebd1c",
    "idf_component.yml": "5082066b420fd416c94295712589210ead08e980",
    "Kconfig": "c11009446ab6286cf5fe769f18f3dceca8ca1156",
    "LICENSE": "d645695673349e3947e8e5ae42332d0ac3164cd7",
    "modules/fft/include/dsps_fft2r.h": "e2e650de6cbc8518a7bfdb83ff0266e0a0776516",
    "modules/fft/include/dsps_fft2r_platform.h": "2eca03fcf4fa8bdf58d6d3fa3d6428f1e1820b59",
    ANSI: "2f5897f52935ab739fd43d66b5e46b898120a177",
    AE32: "da403b1dac4e3b5e85947a599482a24f575a5053",
    COMMON: "540f0281519fbe6ebe86c77902b27d6410c21821",
}
LINK_SYMBOLS = {
    "dsps_fft2r_init_sc16": ANSI,
    "dsps_gen_w_r2_sc16": ANSI,
    "dsps_fft2r_deinit_sc16": ANSI,
    "dsps_fft2r_sc16_ansi_": ANSI,
    "dsps_fft2r_sc16_ae32_": AE32,
    "dsps_bit_rev_sc16_ansi": ANSI,
}
MAX_DB = 128 * 1024 * 1024
MAX_ARTIFACT = 64 * 1024 * 1024


def separate(a, b):
    return not a.is_relative_to(b) and not b.is_relative_to(a)


def check_paths(root, sdk, dsp, out):
    require(dsp.name == "esp-dsp" and dsp.is_dir() and sdk.is_dir(),
            "existing ESP-DSP checkout directory named esp-dsp required")
    require(separate(root, sdk) and separate(root, dsp) and separate(sdk, dsp),
            "qualification inputs must be separate checkouts")
    require(out.is_absolute() and out.name == "esp32" and not os.path.lexists(out) and
            all(separate(out, p) for p in (root, sdk, dsp)),
            "fresh absolute esp32 output directory outside all checkouts required")
    require(out.parent.is_dir(), "output parent must already exist")


def vendor_identity(dsp):
    identity = verify_checkout(dsp, DSP_COMMIT)
    require(identity["tree"] == DSP_TREE, "ESP-DSP pinned tree mismatch")
    # The upstream component enumerates source/include paths. Ignore nothing
    # in the external checkout: ignored extra headers could shadow originals.
    require(not git_text(dsp, "status", "--porcelain", "--untracked-files=all", "--ignored"),
            "ESP-DSP checkout contains ignored/untracked or changed files")
    observations = {}
    for rel, blob in VENDOR_BLOBS.items():
        raw = read_local(dsp, rel, 1024 * 1024)
        require(git_blob(raw) == blob, "ESP-DSP pinned file mismatch: " + rel)
        observations[rel] = {"git_blob": blob, "sha256": sha(raw)}
    return {**identity, "upstream_annotated_tag_object": DSP_TAG_OBJECT,
            "selected_inputs": observations}


def check_config(raw):
    c = config_values(raw)
    for key, value in {
        "CONFIG_IDF_TARGET": '"esp32"', "CONFIG_IDF_TARGET_ESP32": "y",
        "CONFIG_ESPTOOLPY_FLASHSIZE_4MB": "y", "CONFIG_COMPILER_OPTIMIZATION_SIZE": "y",
        "CONFIG_LIBC_PICOLIBC": "y", "CONFIG_DSP_OPTIMIZED": "y",
        "CONFIG_DSP_MAX_FFT_SIZE_512": "y", "CONFIG_DSP_MAX_FFT_SIZE": "512",
        "CONFIG_PARTITION_TABLE_CUSTOM": "y", "CONFIG_PARTITION_TABLE_MD5": "y",
        "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME": '"../../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"',
    }.items():
        require(c.get(key) == value, "DSP config mismatch: " + key)
    for key in ("CONFIG_IDF_TARGET_ESP32C3", "CONFIG_COMPILER_CXX_EXCEPTIONS",
                "CONFIG_COMPILER_CXX_RTTI", "CONFIG_SPIRAM", "CONFIG_ESP_REV_NEW_CHIP_TEST"):
        require(c.get(key, "n") == "n", "DSP config enabled: " + key)
    require(int(c.get("CONFIG_PARTITION_TABLE_OFFSET", "-1"), 0) == 0xe000 and
            int(c.get("CONFIG_ESP_MAIN_TASK_STACK_SIZE", "-1"), 0) == 8192,
            "DSP qualification config bounds")
    low = int(c.get("CONFIG_ESP32_REV_MIN_FULL", "-1"), 0)
    high = int(c.get("CONFIG_ESP_REV_MAX_FULL", "-1"), 0)
    require(low == 300 and int(c.get("CONFIG_ESP_REV_MIN_FULL", "-1"), 0) == low and
            301 <= high <= 65535, "DSP revision scope")
    return low, high


def object_rel(build, cwd, argv, name, owner):
    require(argv.count("-o") == 1 and argv.index("-o") + 1 < len(argv), "DSP compile output")
    output = cwd / argv[argv.index("-o") + 1]
    resolved = output.resolve(strict=True)
    require(resolved.is_relative_to(build) and resolved.is_file(), "DSP object outside build")
    rel = resolved.relative_to(build).as_posix()
    require(rel.startswith(f"esp-idf/{owner}/CMakeFiles/") and rel.endswith("/" + name + ".obj"),
            "DSP object owner/name")
    return rel


def inspect_compile_db(raw, root, sdk, dsp, build):
    expected = {root / MAIN_SOURCE: ("main", "g++"), dsp / ANSI: ("esp-dsp", "gcc"),
                dsp / AE32: ("esp-dsp", "gcc"), dsp / COMMON: ("esp-dsp", "g++")}
    found, hashes, compilers = {}, {}, {}
    rows = strict_json(raw)
    require(isinstance(rows, list) and rows, "DSP compile DB shape")
    vendor_rows = 0
    for row in rows:
        cwd = Path(row["directory"]).resolve(strict=True)
        src = (cwd / row["file"]).resolve(strict=True)
        if src.is_relative_to(dsp):
            vendor_rows += 1
        elif src.is_relative_to(root):
            require(src == root / MAIN_SOURCE, "unexpected first-party DSP TU")
        else:
            require(src.is_relative_to(sdk) or src.is_relative_to(build), "unexpected external DSP compile source")
        if src not in expected:
            continue
        require(src not in found and cwd == build, "duplicate DSP source or wrong working directory")
        owner, suffix = expected[src]
        argv = row.get("arguments") or shlex.split(row["command"])
        require(isinstance(argv, list) and argv and all(isinstance(a, str) for a in argv), "DSP compile arguments")
        compiler = Path(argv[0])
        accepted = ("xtensa-esp32-elf-g++", "xtensa-esp32-elf-c++") if suffix == "g++" else ("xtensa-esp32-elf-gcc",)
        require(compiler.is_absolute() and compiler.name in accepted, "DSP compiler identity")
        actual = compiler.resolve(strict=True)
        require(actual.is_file() and 0 < actual.stat().st_size <= 64 * 1024 * 1024, "DSP compiler size")
        compilers[str(actual)] = sha(actual.read_bytes())
        if owner == "main":
            argv = expand_sdk_response(argv, cwd, build, ("cxxflags",), hashes, "DSP compile")
            standards = [a for a in argv if a.startswith("-std=")]
            opts = [a for a in argv if re.fullmatch(r"-O(?:[0-9sgz]|fast)?", a)]
            require(standards and standards[-1] == "-std=c++20" and opts and opts[-1] == "-Os" and
                    {"-fno-exceptions", "-fno-rtti", "-DLUMA_DSP_LINK_QUALIFICATION_ONLY=1"} <= set(argv) and
                    not {"-fexceptions", "-frtti", "-ffast-math", "-Ofast", "-flto", "-flto=auto"}.intersection(argv),
                    "DSP first-party effective flags")
        require(argv.count("-c") == 1 and argv.index("-c") + 1 < len(argv) and
                (cwd / argv[argv.index("-c") + 1]).resolve(strict=True) == src, "DSP compile source argument")
        rel = MAIN_SOURCE if owner == "main" else src.relative_to(dsp).as_posix()
        found[src] = {"source": rel, "source_sha256": sha(src.read_bytes()),
                      "object": object_rel(build, cwd, argv, src.name, owner)}
    require(set(found) == set(expected), "selected DSP compile rows missing")
    return {"selected_rows": {v["source"]: v for v in found.values()},
            "vendor_compile_db_rows": vendor_rows, "first_party_translation_units": 1,
            "compiler_sha256": compilers, "response_sha256": hashes}


def linked_function(elf, name):
    # Upstream AE32 .S declares STT_FUNC but lacks a .size directive. A zero
    # symbol size is accepted only for that one named assembly function, and
    # still requires its entry and one byte to be file-backed executable code.
    matches = [s for s in elf.symbols if s.name == name]
    require(len(matches) == 1, "DSP unique linked symbol: " + name)
    sym = matches[0]
    require(sym.binding == 1 and sym.kind == 2 and 0 < sym.section < len(elf.sections) and
            (sym.size > 0 or name == "dsps_fft2r_sc16_ae32_"), "DSP executable symbol: " + name)
    width = max(1, sym.size)
    sec = elf.sections[sym.section]
    require(sec.kind == 1 and sec.flags & 6 == 6 and sec.addr <= sym.value and
            sym.value + width <= sec.addr + sec.size and
            any(addr <= sym.value and sym.value + width <= addr + size and
                off + sym.value - addr == sec.offset + sym.value - sec.addr
                for off, addr, size in elf.loads), "DSP linked executable range: " + name)
    return sym


def map_member(text, sym, archive, member, build):
    marker = "Linker script and memory map"
    require(text.count(marker) == 1, "DSP final GNU map marker")
    active = text.split(marker, 1)[1].split("Cross Reference Table", 1)[0]
    expected = (f"{archive}({member})", f"{build.as_posix()}/{archive}({member})")
    # GNU maps may place a long input section on its own line. Match only
    # explicit nonzero owned input spans in the active map, not LOAD mentions.
    pattern = re.compile(r"(?m)^[ \t]+(\.(?:text|iram)[^\s]*)(?:[ \t]+|[ \t]*\r?\n[ \t]+)"
                         r"(0x[0-9a-fA-F]+)[ \t]+(0x[0-9a-fA-F]+)[ \t]+([^\r\n]+?)[ \t]*$")
    found = []
    for m in pattern.finditer(active):
        section, address, size, owner = m.groups()
        address, size = int(address, 16), int(size, 16)
        if owner in expected and size and address <= sym.value and sym.value + max(1, sym.size) <= address + size:
            found.append({"section": section, "member": member, "archive": archive,
                          "symbol_address": sym.value, "symbol_bytes": sym.size,
                          "map_input_bytes": size})
    require(len(found) == 1, "DSP exact map member/range: " + sym.name)
    return found[0]


def pointer_witness(obj, main):
    seen = {}
    literal = {i for i, s in enumerate(obj.sections) if s.name == ".literal.app_main"}
    require(len(literal) <= 1, "DSP entry literal ambiguity")
    for name in LINK_SYMBOLS:
        indices = [i for i, s in enumerate(obj.symbols) if s.name == name]
        require(len(indices) == 1 and obj.symbols[indices[0]].binding == 1 and
                obj.symbols[indices[0]].section == 0, "DSP direct undefined witness: " + name)
        rows = []
        for r in obj.relocations:
            if r.symbol != indices[0] or not r.kind:
                continue
            if r.section in literal:
                require(any(x.kind and x.section == main.section and obj.symbols[x.symbol].section == r.section
                            for x in obj.relocations), "DSP literal lacks code section reference")
            elif r.section != main.section:
                continue
            rows.append({"section": obj.sections[r.section].name, "offset": r.offset, "type": r.kind})
        require(rows, "DSP entry pointer relocation missing: " + name)
        seen[name] = rows
    return seen


def inspect_outputs(root, sdk, dsp, build):
    names = ["compile_commands.json", "sdkconfig", PROJECT + ".elf", PROJECT + ".map",
             PROJECT + ".bin", "partition_table/partition-table.bin"]
    raw = {name: read_local(build, name, MAX_DB if name == "compile_commands.json" else MAX_ARTIFACT)
           for name in names}
    low, high = check_config(raw["sdkconfig"])
    compile_info = inspect_compile_db(raw["compile_commands.json"], root, sdk, dsp, build)
    objects = {key: val["object"] for key, val in compile_info["selected_rows"].items()}
    for rel in objects.values():
        raw[rel] = read_local(build, rel, MAX_ARTIFACT)
    obj = NativeELF(raw[objects[MAIN_SOURCE]], 1)
    main = obj.function("app_main")
    witness = pointer_witness(obj, main)
    linked = NativeELF(raw[PROJECT + ".elf"], 2)
    map_text = raw[PROJECT + ".map"].decode("utf-8")
    report = {"app_main": map_member(map_text, linked_function(linked, "app_main"),
                                     "esp-idf/main/libmain.a", "dsp_qualification.cpp.obj", build)}
    for name, src in LINK_SYMBOLS.items():
        report[name] = map_member(map_text, linked_function(linked, name),
                                  "esp-idf/esp-dsp/libesp-dsp.a", Path(src).name + ".obj", build)
    image = verify_image(raw[PROJECT + ".bin"], "esp32", low, high, verify_elf(raw[PROJECT + ".elf"], "esp32"))
    part = verify_partitions(raw["partition_table/partition-table.bin"],
                             read_local(root, "docs/research/DUAL_PARTITIONS_CANDIDATE.csv", 1024 * 1024))
    hashes = {name: sha(data) for name, data in raw.items()}
    for name, before in raw.items():
        require(read_local(build, name, MAX_DB if name == "compile_commands.json" else MAX_ARTIFACT) == before,
                "DSP build outputs changed during audit")
    return {"compile": compile_info, "linked_symbol_owners": report,
            "entry_pointer_section_relocations": witness, "image": image, "partitions": part,
            "output_sha256": hashes, "caller_workspace_candidate_bytes": 3072,
            "first_party_undefined_symbols": obj.undefined_names()}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--esp-dsp", required=True, type=Path, help="existing exact clean checkout named esp-dsp")
    parser.add_argument("--output", required=True, type=Path, help="fresh absolute esp32 build directory")
    args = parser.parse_args(argv)
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        require(args.output.is_absolute() and args.esp_dsp.is_absolute(), "absolute input/output required")
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        sdk_value = os.environ.get("IDF_PATH")
        require(sdk_value, "active verified SDK required (IDF_PATH)")
        sdk = Path(sdk_value).resolve(strict=True)
        dsp = args.esp_dsp.resolve(strict=True)
        require(not os.path.lexists(args.output), "DSP output already exists")
        out = args.output.parent.resolve(strict=True) / args.output.name
        check_paths(ROOT, sdk, dsp, out)
        require((sdk / "tools/idf.py").is_file() and (sdk / "tools/cmake/project.cmake").is_file(), "SDK files missing")
        source_id, sdk_id = verify_checkout(ROOT, args.source_commit), verify_checkout(sdk, CANDIDATE)
        require(sdk_id["tree"] == SDK_TREE, "SDK pinned tree mismatch")
        dsp_id = vendor_identity(dsp)
        out.mkdir(exist_ok=False)
        command = [sys.executable, str(sdk / "tools/idf.py"), "-G", "Ninja", "-C", str(ROOT / PROJECT_PATH),
                   "-B", str(out), "-DLUMA_BUILD_MODE=esp-dsp-qualification", "-DIDF_TARGET=esp32",
                   "-DLUMA_ESP_DSP_SOURCE=" + str(dsp), "-DSDKCONFIG=" + str(out / "sdkconfig"), "build"]
        env = dict(os.environ, IDF_COMPONENT_MANAGER="0", PYTHONDONTWRITEBYTECODE="1")
        print("ESP-DSP non-product compile/link, no managed component downloads or flash", flush=True)
        print(command, flush=True)
        result = subprocess.run(command, check=False, env=env).returncode
        if result:
            return result
        report = inspect_outputs(ROOT, sdk, dsp, out)
        require(verify_checkout(ROOT, args.source_commit) == source_id and verify_checkout(sdk, CANDIDATE) == sdk_id and
                vendor_identity(dsp) == dsp_id, "checkout changed during DSP qualification")
        receipt = {"schema": 1, "kind": "esp-dsp-qualification-compile-link-only", "status": "PASS", "target": "esp32",
                   "source_checkout": source_id, "sdk_checkout": sdk_id, "dsp_checkout": dsp_id,
                   "managed_component_manager": "disabled", **report,
                   "vendor_runtime_global_state_allocation_numeric_scaling": "NOT RUN",
                   "actual_backend_execution": "NOT RUN", "product_composition": "NOT RUN",
                   "hardware_performance": "NOT RUN", "license_release_approval": "NOT RUN",
                   "elf_bin_content_equivalence": "NOT ATTESTED", "physical": "NOT RUN", "flash_authorized": False}
        with (out / "esp_dsp_qualification.json").open("x", encoding="utf-8") as stream:
            json.dump(receipt, stream, indent=2, sort_keys=True)
            stream.write("\n")
        print(json.dumps({"status": "PASS", "receipt": str(out / "esp_dsp_qualification.json"),
                          "runtime": "NOT RUN", "physical": "NOT RUN"}), flush=True)
        return 0
    except (Rejected, OSError, ValueError, KeyError, TypeError, AttributeError, UnicodeError,
            struct.error, subprocess.SubprocessError) as exc:
        print(f"ESP-DSP qualification rejected: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
