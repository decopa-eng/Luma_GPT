#!/usr/bin/env python3
"""Compile/link local exact ESP-MQTT and cJSON candidates; no fetch or execution."""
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
# Reuse the previously exercised isolated ELF/map ownership checks. These
# functions require real active executable ranges, not LOAD/archive mentions.
from qualify_esp_dsp import separate, object_rel, linked_function, map_member, MAX_DB, MAX_ARTIFACT
from native_symbols import NativeELF

SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
MQTT_COMMIT = "2c3e1e0942afcc5b3cea2710ffe220fe699da02a"
MQTT_TREE = "f3b5a05eccfc42412d055f7afed8c02859565918"
WRAPPER_COMMIT = "0f5afa2f5be33f4f4979238041d5c38f3694ed13"
WRAPPER_TREE = "787af03eda6a982e1988afa3979b544c022e37e2"
CJSON_COMMIT = "b2890c8d76bbb64e710585ebc0a917196b9c67e7"
CJSON_TREE = "ab2a8925131e889e06c7925f3fcd613ce094c1dd"
PROJECT = "luma_managed_qualification_not_product"
PROJECT_PATH = "qualification/managed-components"
MAIN_SOURCE = PROJECT_PATH + "/main/managed_qualification.cpp"
MQTT_BLOBS = {
    "CMakeLists.txt": "8f86e9d257cc7470b361a25feda5c6278fd69969",
    "idf_component.yml": "adf10f40ab93a3efd7f1f28ed91e82673615cce6",
    "Kconfig": "d438858b9e7177a00a33540553f285f43d4e832e",
    "include/mqtt_client.h": "4627585bcd8054df8df9121161a20bfc5ea0154e",
    "mqtt_client.c": "dd0ca7f2146b3345471c769391943aa86551a4a2",
    "lib/mqtt_msg.c": "582fc92d80b1229b910851b728cbcf2ec72345c3",
    "lib/mqtt_outbox.c": "6e63b198e202824d7cf4cb472e8e0888eaf6c21b",
    "lib/platform_esp32_idf.c": "a84e6fbf65b39114d58f39a62b1f277e64aef820",
}
WRAPPER_BLOBS = {
    "cjson/CMakeLists.txt": "521cf8ed1809f6f4d5b130f69b76c82b5227b3ca",
    "cjson/idf_component.yml": "0b28f12d3cc562af0eb1abd73539b6f273a8f336",
    "cjson/Kconfig": "86285124f1664739226d977c949d979400884629",
}
CJSON_BLOBS = {
    "cJSON.h": "cab5feb427725f8e5c82287f7fe59481b609b9b5",
    "cJSON.c": "88c2d95b313132abde96d0f6e200789c771fc1e1",
    "cJSON_Utils.c": "8fa24f8e9bf452cf1ba49d1325c85423ce742c74",
}
LINK_SYMBOLS = {
    "esp_mqtt_client_init": ("mqtt", "mqtt_client.c"),
    "esp_mqtt_client_register_event": ("mqtt", "mqtt_client.c"),
    "esp_mqtt_client_subscribe_single": ("mqtt", "mqtt_client.c"),
    "esp_mqtt_client_enqueue": ("mqtt", "mqtt_client.c"),
    "esp_mqtt_client_stop": ("mqtt", "mqtt_client.c"),
    "esp_mqtt_client_destroy": ("mqtt", "mqtt_client.c"),
    "cJSON_ParseWithLengthOpts": ("cjson", "cJSON.c"),
    "cJSON_PrintPreallocated": ("cjson", "cJSON.c"),
    "cJSON_Delete": ("cjson", "cJSON.c"),
}


def check_paths(root, sdk, mqtt, wrapper, out):
    inputs = (root, sdk, mqtt, wrapper)
    require(mqtt.name == "mqtt" and all(p.is_dir() for p in inputs),
            "existing input checkouts required (ESP-MQTT directory named mqtt)")
    require(all(separate(a, b) for i, a in enumerate(inputs) for b in inputs[i+1:]),
            "qualification inputs must be separate checkouts")
    require(out.is_absolute() and out.name == "esp32" and not os.path.lexists(out) and
            all(separate(out, p) for p in inputs) and out.parent.is_dir(),
            "fresh absolute esp32 output outside all checkouts with existing parent required")


def observations(root, blobs):
    result = {}
    for rel, blob in blobs.items():
        raw = read_local(root, rel, 1024 * 1024)
        require(git_blob(raw) == blob, "managed component pinned blob mismatch: " + rel)
        result[rel] = {"git_blob": blob, "sha256": sha(raw)}
    return result


def exact_vendor(root, commit, tree, blobs):
    identity = verify_checkout(root, commit)
    require(identity["tree"] == tree, "managed component pinned tree mismatch")
    require(not git_text(root, "status", "--porcelain", "--untracked-files=all", "--ignored",
                         "--ignore-submodules=none"),
            "vendor checkout contains ignored/untracked or changed files")
    return {**identity, "selected_inputs": observations(root, blobs)}


def wrapper_identity(wrapper):
    # The wrapper is a monorepo. Its tree and clean worktree are checked,
    # but unrelated gitlinks may remain uninitialized. Only cjson/ is passed
    # to the SDK. Never initialize any submodule on the owner's behalf.
    require(Path(git_text(wrapper, "rev-parse", "--show-toplevel")).resolve() == wrapper and
            git_text(wrapper, "rev-parse", "HEAD") == WRAPPER_COMMIT and
            git_text(wrapper, "rev-parse", "HEAD^{tree}") == WRAPPER_TREE,
            "cJSON wrapper checkout commit/tree mismatch")
    require(not git_text(wrapper, "status", "--porcelain", "--untracked-files=all",
                         "--ignore-submodules=none"),
            "cJSON wrapper working tree is not clean")
    require(not git_text(wrapper, "status", "--porcelain", "--untracked-files=all", "--ignored",
                         "--ignore-submodules=none", "--", "cjson"),
            "cJSON selected wrapper subtree contains ignored or changed files")
    paths = [p for p in git_text(wrapper, "ls-files", "-v", "-z", "--", "cjson").split("\0") if p]
    require(paths and all(p.startswith("H ") and (wrapper / p[2:]).exists() for p in paths),
            "cJSON selected wrapper paths incomplete or masked")
    gitlink = git_text(wrapper, "ls-tree", "HEAD", "cjson/cJSON")
    require(gitlink == "160000 commit " + CJSON_COMMIT + "\tcjson/cJSON",
            "cJSON exact nested gitlink mismatch")
    nested = wrapper / "cjson/cJSON"
    require(nested.resolve(strict=True) == nested and not (wrapper / "cjson").is_symlink(),
            "cJSON wrapper/nested source layout")
    return {"commit": WRAPPER_COMMIT, "tree": WRAPPER_TREE, "selected_inputs": observations(wrapper, WRAPPER_BLOBS),
            "nested_cjson": exact_vendor(nested, CJSON_COMMIT, CJSON_TREE, CJSON_BLOBS),
            "unrelated_wrapper_gitlinks": "NOT REQUIRED"}


def check_config(raw):
    c = config_values(raw)
    for key, value in {
        "CONFIG_IDF_TARGET": '"esp32"', "CONFIG_IDF_TARGET_ESP32": "y",
        "CONFIG_ESPTOOLPY_FLASHSIZE_4MB": "y", "CONFIG_COMPILER_OPTIMIZATION_SIZE": "y",
        "CONFIG_LIBC_PICOLIBC": "y", "CONFIG_MQTT_PROTOCOL_311": "y",
        "CONFIG_MQTT_TRANSPORT_SSL": "y",
        "CONFIG_CJSON_NESTING_LIMIT": "16", "CONFIG_CJSON_CIRCULAR_LIMIT": "32",
        "CONFIG_PARTITION_TABLE_CUSTOM": "y", "CONFIG_PARTITION_TABLE_MD5": "y",
        "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME": '"../../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"',
    }.items():
        require(c.get(key) == value, "managed component config mismatch: " + key)
    for key in ("CONFIG_IDF_TARGET_ESP32C3", "CONFIG_COMPILER_CXX_EXCEPTIONS",
                "CONFIG_COMPILER_CXX_RTTI", "CONFIG_SPIRAM", "CONFIG_ESP_REV_NEW_CHIP_TEST",
                "CONFIG_MQTT_PROTOCOL_5", "CONFIG_MQTT_TRANSPORT_WEBSOCKET", "CONFIG_MQTT_TRANSPORT_WEBSOCKET_SECURE"):
        require(c.get(key, "n") == "n", "managed component config enabled: " + key)
    require(int(c.get("CONFIG_PARTITION_TABLE_OFFSET", "-1"), 0) == 0xe000 and
            int(c.get("CONFIG_ESP_MAIN_TASK_STACK_SIZE", "-1"), 0) == 8192,
            "managed component qualification config bounds")
    low = int(c.get("CONFIG_ESP32_REV_MIN_FULL", "-1"), 0)
    high = int(c.get("CONFIG_ESP_REV_MAX_FULL", "-1"), 0)
    require(low == 300 and int(c.get("CONFIG_ESP_REV_MIN_FULL", "-1"), 0) == low and
            301 <= high <= 65535, "managed component revision scope")
    return low, high


def inspect_compile_db(raw, root, sdk, mqtt, wrapper, build):
    cjson = wrapper / "cjson/cJSON"
    expected = {root / MAIN_SOURCE: ("main", "g++"),
                mqtt / "mqtt_client.c": ("mqtt", "gcc"),
                mqtt / "lib/mqtt_msg.c": ("mqtt", "gcc"),
                mqtt / "lib/mqtt_outbox.c": ("mqtt", "gcc"),
                mqtt / "lib/platform_esp32_idf.c": ("mqtt", "gcc"),
                cjson / "cJSON.c": ("cjson", "gcc"),
                cjson / "cJSON_Utils.c": ("cjson", "gcc")}
    found, hashes, compilers = {}, {}, {}
    rows = strict_json(raw)
    require(isinstance(rows, list) and rows, "managed component compile DB shape")
    for row in rows:
        cwd = Path(row["directory"]).resolve(strict=True)
        src = (cwd / row["file"]).resolve(strict=True)
        if any(src.is_relative_to(p) for p in (root, mqtt, wrapper)):
            require(src in expected, "unexpected first-party or vendor compilation source: " + str(src))
        else:
            require(src.is_relative_to(sdk) or src.is_relative_to(build),
                    "unexpected external compile source")
        if src not in expected:
            continue
        require(src not in found and cwd == build, "duplicate source or wrong working directory")
        owner, suffix = expected[src]
        argv = row.get("arguments") or shlex.split(row["command"])
        require(isinstance(argv, list) and argv and all(isinstance(a, str) for a in argv), "compile arguments")
        compiler = Path(argv[0])
        accepted = ("xtensa-esp32-elf-g++", "xtensa-esp32-elf-c++") if suffix == "g++" else ("xtensa-esp32-elf-gcc",)
        require(compiler.is_absolute() and compiler.name in accepted, "compiler identity")
        actual = compiler.resolve(strict=True)
        require(actual.is_file() and 0 < actual.stat().st_size <= 64 * 1024 * 1024, "compiler size")
        if str(actual) not in compilers:
            compilers[str(actual)] = sha(actual.read_bytes())
        if owner != "main":
            argv = expand_sdk_response(argv, cwd, build, ("cflags",), hashes, "managed component compile")
        if owner == "main":
            argv = expand_sdk_response(argv, cwd, build, ("cxxflags",), hashes, "managed component compile")
            standards = [a for a in argv if a.startswith("-std=")]
            opts = [a for a in argv if re.fullmatch(r"-O(?:[0-9sgz]|fast)?", a)]
            require(standards and standards[-1] == "-std=c++20" and opts and opts[-1] == "-Os" and
                    {"-fno-exceptions", "-fno-rtti", "-DLUMA_MANAGED_LINK_QUALIFICATION_ONLY=1"} <= set(argv) and
                    not {"-fexceptions", "-frtti", "-ffast-math", "-Ofast", "-flto", "-flto=auto"}.intersection(argv),
                    "first-party effective flags")
        includes = {a[2:] for a in argv if a.startswith("-I") and len(a) > 2}
        includes.update(argv[i+1] for i, a in enumerate(argv[:-1]) if a == "-I")
        if owner in ("main", "mqtt"):
            require(str(mqtt / "include") in includes,
                    "pinned MQTT public include directory missing")
        if owner in ("main", "cjson"):
            require(str(cjson) in includes, "pinned cJSON include directory missing")
            require({"-DCJSON_NESTING_LIMIT=16", "-DCJSON_CIRCULAR_LIMIT=32"} <= set(argv),
                    "cJSON effective candidate limits missing")
            require(not any(a.startswith("-DCJSON_NESTING_LIMIT=") and a != "-DCJSON_NESTING_LIMIT=16" or
                            a.startswith("-DCJSON_CIRCULAR_LIMIT=") and a != "-DCJSON_CIRCULAR_LIMIT=32" for a in argv),
                    "conflicting cJSON candidate limits")
        require(argv.count("-c") == 1 and argv.index("-c") + 1 < len(argv) and
                (cwd / argv[argv.index("-c") + 1]).resolve(strict=True) == src, "compile source argument")
        rel = MAIN_SOURCE if owner == "main" else owner + "/" + src.relative_to(mqtt if owner == "mqtt" else cjson).as_posix()
        found[src] = {"source": rel, "source_sha256": sha(src.read_bytes()),
                      "object": object_rel(build, cwd, argv, src.name, owner)}
    require(set(found) == set(expected), "selected compile rows missing")
    return {"selected_rows": {v["source"]: v for v in found.values()},
            "vendor_compile_db_rows": 6, "first_party_translation_units": 1,
            "compiler_sha256": compilers, "response_sha256": hashes}


def pointer_witness(obj, main):
    seen = {}
    literal = {i for i, s in enumerate(obj.sections) if s.name == ".literal.app_main"}
    require(len(literal) <= 1, "managed component entry literal ambiguity")
    for name in LINK_SYMBOLS:
        indices = [i for i, s in enumerate(obj.symbols) if s.name == name]
        require(len(indices) == 1 and obj.symbols[indices[0]].binding == 1 and
                obj.symbols[indices[0]].section == 0, "managed component direct undefined witness: " + name)
        rows = []
        for r in obj.relocations:
            if r.symbol != indices[0] or not r.kind:
                continue
            if r.section in literal:
                require(any(x.kind and x.section == main.section and obj.symbols[x.symbol].section == r.section
                            for x in obj.relocations), "managed component literal lacks code section reference")
            elif r.section != main.section:
                continue
            rows.append({"section": obj.sections[r.section].name, "offset": r.offset, "type": r.kind})
        require(rows, "managed component entry pointer relocation missing: " + name)
        seen[name] = rows
    return seen


def inspect_outputs(root, sdk, mqtt, wrapper, build):
    names = ["compile_commands.json", "sdkconfig", PROJECT + ".elf", PROJECT + ".map",
             PROJECT + ".bin", "partition_table/partition-table.bin"]
    raw = {name: read_local(build, name, MAX_DB if name == "compile_commands.json" else MAX_ARTIFACT)
           for name in names}
    low, high = check_config(raw["sdkconfig"])
    compile_info = inspect_compile_db(raw["compile_commands.json"], root, sdk, mqtt, wrapper, build)
    objects = {key: val["object"] for key, val in compile_info["selected_rows"].items()}
    for rel in objects.values():
        raw[rel] = read_local(build, rel, MAX_ARTIFACT)
    obj = NativeELF(raw[objects[MAIN_SOURCE]], 1)
    main = obj.function("app_main")
    witness = pointer_witness(obj, main)
    linked = NativeELF(raw[PROJECT + ".elf"], 2)
    map_text = raw[PROJECT + ".map"].decode("utf-8")
    report = {"app_main": map_member(map_text, linked_function(linked, "app_main"),
                                     "esp-idf/main/libmain.a", "managed_qualification.cpp.obj", build)}
    for name, (owner, src) in LINK_SYMBOLS.items():
        report[name] = map_member(map_text, linked_function(linked, name),
                                  f"esp-idf/{owner}/lib{owner}.a", Path(src).name + ".obj", build)
    image = verify_image(raw[PROJECT + ".bin"], "esp32", low, high, verify_elf(raw[PROJECT + ".elf"], "esp32"))
    part = verify_partitions(raw["partition_table/partition-table.bin"],
                             read_local(root, "docs/research/DUAL_PARTITIONS_CANDIDATE.csv", 1024 * 1024))
    hashes = {name: sha(data) for name, data in raw.items()}
    for name, before in raw.items():
        require(read_local(build, name, MAX_DB if name == "compile_commands.json" else MAX_ARTIFACT) == before,
                "managed component build outputs changed during audit")
    return {"compile": compile_info, "linked_symbol_owners": report,
            "entry_pointer_section_relocations": witness, "image": image, "partitions": part,
            "output_sha256": hashes, "candidate_cjson_nesting_limit": 16, "candidate_cjson_circular_limit": 32,
            "first_party_undefined_symbols": obj.undefined_names()}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--mqtt", required=True, type=Path, help="existing pinned ESP-MQTT root named mqtt")
    parser.add_argument("--cjson-wrapper", required=True, type=Path, help="existing idf-extra-components wrapper checkout")
    parser.add_argument("--output", required=True, type=Path, help="fresh absolute esp32 build directory")
    args = parser.parse_args(argv)
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        require(all(p.is_absolute() for p in (args.output, args.mqtt, args.cjson_wrapper)),
                "absolute input/output required")
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        sdk_value = os.environ.get("IDF_PATH")
        require(sdk_value, "active verified SDK required (IDF_PATH)")
        sdk = Path(sdk_value).resolve(strict=True)
        mqtt = args.mqtt.resolve(strict=True)
        wrapper = args.cjson_wrapper.resolve(strict=True)
        require(not os.path.lexists(args.output), "output already exists")
        out = args.output.parent.resolve(strict=True) / args.output.name
        check_paths(ROOT, sdk, mqtt, wrapper, out)
        require((sdk / "tools/idf.py").is_file() and (sdk / "tools/cmake/project.cmake").is_file(), "SDK files missing")
        source_id, sdk_id = verify_checkout(ROOT, args.source_commit), verify_checkout(sdk, CANDIDATE)
        require(sdk_id["tree"] == SDK_TREE, "SDK pinned tree mismatch")
        mqtt_id = exact_vendor(mqtt, MQTT_COMMIT, MQTT_TREE, MQTT_BLOBS)
        wrapper_id = wrapper_identity(wrapper)
        out.mkdir(exist_ok=False)
        command = [sys.executable, str(sdk / "tools/idf.py"), "-G", "Ninja", "-C", str(ROOT / PROJECT_PATH),
                   "-B", str(out), "-DLUMA_BUILD_MODE=managed-components-qualification", "-DIDF_TARGET=esp32",
                   "-DLUMA_MQTT_SOURCE=" + str(mqtt), "-DLUMA_CJSON_COMPONENT=" + str(wrapper / "cjson"),
                   "-DSDKCONFIG=" + str(out / "sdkconfig"), "build"]
        env = dict(os.environ, IDF_COMPONENT_MANAGER="0", PYTHONDONTWRITEBYTECODE="1")
        print("Managed components non-product compile/link; no downloads or flash", flush=True)
        print(command, flush=True)
        result = subprocess.run(command, check=False, env=env).returncode
        if result:
            return result
        report = inspect_outputs(ROOT, sdk, mqtt, wrapper, out)
        require(verify_checkout(ROOT, args.source_commit) == source_id and verify_checkout(sdk, CANDIDATE) == sdk_id and
                exact_vendor(mqtt, MQTT_COMMIT, MQTT_TREE, MQTT_BLOBS) == mqtt_id and wrapper_identity(wrapper) == wrapper_id,
                "checkout changed during qualification")
        receipt = {"schema": 1, "kind": "managed-components-qualification-compile-link-only",
                   "status": "PASS", "target": "esp32",
                   "source_checkout": source_id, "sdk_checkout": sdk_id, "mqtt_checkout": mqtt_id,
                   "cjson_wrapper_checkout": wrapper_id, "managed_component_manager": "disabled", **report,
                   "mqtt_tls_connection_session_event_fragment_outbox_behavior": "NOT RUN",
                   "cjson_parse_print_allocation_limits_runtime": "NOT RUN",
                   "registry_artifact_hash_lockfile_release_pins": "NOT ATTESTED",
                   "product_composition": "NOT RUN", "license_release_approval": "NOT RUN",
                   "elf_bin_content_equivalence": "NOT ATTESTED", "physical": "NOT RUN",
                   "flash_authorized": False}
        with (out / "managed_components_qualification.json").open("x", encoding="utf-8") as stream:
            json.dump(receipt, stream, indent=2, sort_keys=True)
            stream.write("\n")
        print(json.dumps({"status": "PASS", "receipt": str(out / "managed_components_qualification.json"),
                          "runtime": "NOT RUN", "physical": "NOT RUN"}), flush=True)
        return 0
    except (Rejected, OSError, ValueError, KeyError, TypeError, AttributeError, UnicodeError,
            struct.error, subprocess.SubprocessError) as exc:
        print(f"Managed components qualification rejected: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
