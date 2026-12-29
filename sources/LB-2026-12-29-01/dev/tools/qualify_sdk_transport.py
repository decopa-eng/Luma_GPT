#!/usr/bin/env python3
"""Compile/link an isolated pinned SDK TLS/PSA/WS qualification witness; never run or flash it."""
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
from build_qualification import CANDIDATE, ROOT, verify_checkout
from audit_qualification import (Rejected, require, read_local, sha, git_blob, strict_json,
                                 config_values, expand_sdk_response, verify_elf,
                                 verify_image, verify_partitions)
sys.path.insert(0, str(ROOT / "tools/architecture_guard"))
from native_symbols import NativeELF


SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
MBEDTLS_PATH = "components/mbedtls/mbedtls"
MBEDTLS_COMMIT = "ce3f3485a121c100f58f36d700cb35b060f6e866"
MBEDTLS_TREE = "31324f0c9127a0b5c54ba4be2f955a23a3f5d7c0"
PROJECT = "luma_sdk_transport_qualification_not_product"
PROJECT_PATH = "qualification/sdk-transport"
MAIN_SOURCE = PROJECT_PATH + "/main/sdk_transport_qualification.cpp"
SDK_BLOBS = {
    "components/esp-tls/esp_tls.h": "5f84f10813b77f7a59952934b6a7cbb904e6d9ea",
    "components/esp-tls/Kconfig": "185c158e6c8bca69d5e04bd3f13a645c99fb4f1a",
    "components/esp-tls/CMakeLists.txt": "44207ecab9075abfa5b12d1953561fa8ea79f274",
    "components/esp-tls/esp_tls.c": "b879e73d8bf851445b3053b8750551ff8b51d17e",
    "components/esp_http_server/include/esp_http_server.h": "f03a5cf95f30b57fc029162c1ea8f824fd69ad67",
    "components/esp_http_server/Kconfig": "f606cfb3caeb9b648e41dbc123f0efe99e623ed3",
    "components/esp_http_server/CMakeLists.txt": "25bc836276bc04357f63dd5c9bdda2afe5cf2742",
    "components/esp_http_server/src/httpd_ws.c": "fa6e1fc3d2982991880f3712c81ce3bc178cb92d",
    "components/esp_http_server/src/httpd_uri.c": "75b45561436e3edee2e126ff0fd30abfed394f61",
    "components/esp_https_server/include/esp_https_server.h": "499891261d1e7e638346012171a03db6b5b93e35",
    "components/esp_https_server/CMakeLists.txt": "1529a810c1400294dcd5678dfadb71ddd0ad1e73",
    "components/esp_https_server/src/https_server.c": "16af012c2cb6c4ee563a7aa23c3891b9a5e8e856",
    "components/mbedtls/Kconfig": "069b15c467205e486cfaf9beed1928e7e5ab4798",
    "components/mbedtls/CMakeLists.txt": "fd23858f12192db6d30101667285cf5935f8e1f6",
    "components/mbedtls/mbedtls/CMakeLists.txt": "643600b3df7f6905982c218e8a434eb320b7d320",
    "components/mbedtls/mbedtls/tf-psa-crypto/CMakeLists.txt": "d658212790e2631007ce7c44f5d349475f886550",
    "components/mbedtls/mbedtls/tf-psa-crypto/core/CMakeLists.txt": "2475430ac6bfcb457554a527f49c96fa71a6cbde",
    "components/mbedtls/mbedtls/tf-psa-crypto/core/psa_crypto.c": "c6f165d29eff19a48a4646a9b80113c1380c3f5e",
    "components/mbedtls/mbedtls/tf-psa-crypto/include/psa/crypto.h": "1bd257431f28fb53a8ccd4a71030465635befaf6",
}
LINK_SYMBOLS = {
    "esp_tls_init": "components/esp-tls/esp_tls.c",
    "esp_tls_conn_new_async": "components/esp-tls/esp_tls.c",
    "esp_tls_conn_destroy": "components/esp-tls/esp_tls.c",
    "httpd_ssl_start": "components/esp_https_server/src/https_server.c",
    "httpd_ssl_stop": "components/esp_https_server/src/https_server.c",
    "httpd_register_uri_handler": "components/esp_http_server/src/httpd_uri.c",
    "httpd_ws_recv_frame_part": "components/esp_http_server/src/httpd_ws.c",
    "httpd_ws_send_frame": "components/esp_http_server/src/httpd_ws.c",
    "httpd_ws_get_fd_info": "components/esp_http_server/src/httpd_ws.c",
    "psa_crypto_init": "components/mbedtls/mbedtls/tf-psa-crypto/core/psa_crypto.c",
    "psa_hash_compute": "components/mbedtls/mbedtls/tf-psa-crypto/core/psa_crypto.c",
    "psa_destroy_key": "components/mbedtls/mbedtls/tf-psa-crypto/core/psa_crypto.c",
}
SDK_ARCHIVES = {
    "components/esp-tls/esp_tls.c": "esp-idf/esp-tls/libesp-tls.a",
    "components/esp_https_server/src/https_server.c": "esp-idf/esp_https_server/libesp_https_server.a",
    "components/esp_http_server/src/httpd_uri.c": "esp-idf/esp_http_server/libesp_http_server.a",
    "components/esp_http_server/src/httpd_ws.c": "esp-idf/esp_http_server/libesp_http_server.a",
    "components/mbedtls/mbedtls/tf-psa-crypto/core/psa_crypto.c": "esp-idf/mbedtls/mbedtls/tf-psa-crypto/core/libtfpsacrypto.a",
}
MAX_DB = 128 * 1024 * 1024
MAX_ARTIFACT = 64 * 1024 * 1024


def separate(a, b):
    return not a.is_relative_to(b) and not b.is_relative_to(a)


def check_paths(root, sdk, out):
    require(sdk.is_dir() and separate(root, sdk), "SDK checkout must be separate")
    require(out.is_absolute() and out.name == "esp32" and not os.path.lexists(out) and
            all(separate(out, p) for p in (root, sdk)),
            "fresh absolute esp32 output directory outside both checkouts required")
    require(out.parent.is_dir(), "output parent must already exist")


def sdk_identity(sdk):
    identity = verify_checkout(sdk, CANDIDATE)
    require(identity["tree"] == SDK_TREE, "SDK pinned tree mismatch")
    mbed = verify_checkout((sdk / MBEDTLS_PATH).resolve(strict=True), MBEDTLS_COMMIT)
    require(mbed["tree"] == MBEDTLS_TREE, "MbedTLS pinned tree mismatch")
    observed = {}
    for rel, blob in SDK_BLOBS.items():
        raw = read_local(sdk, rel, 2 * 1024 * 1024)
        require(git_blob(raw) == blob, "SDK pinned file mismatch: " + rel)
        observed[rel] = {"git_blob": blob, "sha256": sha(raw)}
    return {**identity, "mbedtls_checkout": mbed, "selected_inputs": observed}


def check_config(raw):
    c = config_values(raw)
    for key, value in {
        "CONFIG_IDF_TARGET": '"esp32"', "CONFIG_IDF_TARGET_ESP32": "y",
        "CONFIG_ESPTOOLPY_FLASHSIZE_4MB": "y", "CONFIG_COMPILER_OPTIMIZATION_SIZE": "y",
        "CONFIG_LIBC_PICOLIBC": "y",
        "CONFIG_ESP_TLS_USING_MBEDTLS": "y",
        "CONFIG_HTTPD_WS_SUPPORT": "y",
        "CONFIG_HTTPD_WS_STRICTER_RFC6455": "y",
        "CONFIG_HTTPD_WS_PRE_HANDSHAKE_CB_SUPPORT": "y",
        "CONFIG_HTTPD_WS_POST_HANDSHAKE_CB_SUPPORT": "y",
        "CONFIG_MBEDTLS_HAVE_TIME": "y",
        "CONFIG_MBEDTLS_HAVE_TIME_DATE": "y",
        "CONFIG_MBEDTLS_SSL_PROTO_TLS1_2": "y",
        "CONFIG_PARTITION_TABLE_CUSTOM": "y", "CONFIG_PARTITION_TABLE_MD5": "y",
        "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME": '"../../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"',
    }.items():
        require(c.get(key) == value, "SDK transport config mismatch: " + key)
    for key in ("CONFIG_IDF_TARGET_ESP32C3", "CONFIG_COMPILER_CXX_EXCEPTIONS",
                "CONFIG_COMPILER_CXX_RTTI", "CONFIG_SPIRAM", "CONFIG_ESP_REV_NEW_CHIP_TEST",
                "CONFIG_ESP_TLS_INSECURE", "CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY",
                "CONFIG_ESP_TLS_SERVER_MIN_AUTH_MODE_OPTIONAL"):
        require(c.get(key, "n") == "n", "SDK transport config enabled: " + key)
    require(int(c.get("CONFIG_PARTITION_TABLE_OFFSET", "-1"), 0) == 0xe000 and
            int(c.get("CONFIG_ESP_MAIN_TASK_STACK_SIZE", "-1"), 0) == 8192,
            "SDK transport qualification config bounds")
    low = int(c.get("CONFIG_ESP32_REV_MIN_FULL", "-1"), 0)
    high = int(c.get("CONFIG_ESP_REV_MAX_FULL", "-1"), 0)
    require(low == 300 and int(c.get("CONFIG_ESP_REV_MIN_FULL", "-1"), 0) == low and
            301 <= high <= 65535, "SDK transport revision scope")
    return low, high


def object_rel(build, cwd, argv, name, archive):
    require(argv.count("-o") == 1 and argv.index("-o") + 1 < len(argv), "SDK transport compile output")
    resolved = (cwd / argv[argv.index("-o") + 1]).resolve(strict=True)
    require(resolved.is_relative_to(build) and resolved.is_file(), "SDK transport object outside build")
    rel = resolved.relative_to(build).as_posix()
    owner = str(Path(archive).parent.as_posix())
    require(rel.startswith(owner + "/CMakeFiles/") and rel.endswith("/" + name + ".obj"),
            "SDK transport object owner/name")
    return rel


def inspect_compile_db(raw, root, sdk, build):
    expected = {root / MAIN_SOURCE: ("esp-idf/main/libmain.a", "g++")}
    expected.update({sdk / src: (archive, "gcc") for src, archive in SDK_ARCHIVES.items()})
    found, hashes, compilers = {}, {}, {}
    rows = strict_json(raw)
    require(isinstance(rows, list) and rows, "SDK transport compile DB shape")
    sdk_rows = 0
    for row in rows:
        cwd = Path(row["directory"]).resolve(strict=True)
        src = (cwd / row["file"]).resolve(strict=True)
        if src.is_relative_to(sdk):
            sdk_rows += 1
        elif src.is_relative_to(root):
            require(src == root / MAIN_SOURCE, "unexpected first-party SDK transport TU")
        else:
            require(src.is_relative_to(build), "unexpected external SDK transport compile source")
        if src not in expected:
            continue
        require(src not in found and cwd == build, "duplicate selected SDK transport source or wrong working directory")
        archive, suffix = expected[src]
        argv = row.get("arguments") or shlex.split(row["command"])
        require(isinstance(argv, list) and argv and all(isinstance(a, str) for a in argv), "SDK transport compile arguments")
        compiler = Path(argv[0])
        accepted = ("xtensa-esp32-elf-g++", "xtensa-esp32-elf-c++") if suffix == "g++" else ("xtensa-esp32-elf-gcc",)
        require(compiler.is_absolute() and compiler.name in accepted, "SDK transport compiler identity")
        actual = compiler.resolve(strict=True)
        require(actual.is_file() and 0 < actual.stat().st_size <= 64 * 1024 * 1024, "SDK transport compiler size")
        compilers[str(actual)] = sha(actual.read_bytes())
        if src == root / MAIN_SOURCE:
            argv = expand_sdk_response(argv, cwd, build, ("cxxflags",), hashes, "SDK transport compile")
            standards = [a for a in argv if a.startswith("-std=")]
            opts = [a for a in argv if re.fullmatch(r"-O(?:[0-9sgz]|fast)?", a)]
            require(standards and standards[-1] == "-std=c++20" and opts and opts[-1] == "-Os" and
                    {"-fno-exceptions", "-fno-rtti", "-DLUMA_SDK_TRANSPORT_LINK_QUALIFICATION_ONLY=1"} <= set(argv) and
                    not {"-fexceptions", "-frtti", "-ffast-math", "-Ofast", "-flto", "-flto=auto"}.intersection(argv),
                    "SDK transport first-party effective flags")
        require(argv.count("-c") == 1 and argv.index("-c") + 1 < len(argv) and
                (cwd / argv[argv.index("-c") + 1]).resolve(strict=True) == src, "SDK transport compile source argument")
        rel = MAIN_SOURCE if src == root / MAIN_SOURCE else src.relative_to(sdk).as_posix()
        found[src] = {"source": rel, "source_sha256": sha(src.read_bytes()),
                      "object": object_rel(build, cwd, argv, src.name, archive)}
    require(set(found) == set(expected), "selected SDK transport compile rows missing")
    return {"selected_rows": {v["source"]: v for v in found.values()},
            "sdk_compile_db_rows": sdk_rows, "first_party_translation_units": 1,
            "compiler_sha256": compilers, "response_sha256": hashes}


def linked_function(elf, name):
    matches = [s for s in elf.symbols if s.name == name]
    require(len(matches) == 1, "SDK transport unique linked symbol: " + name)
    sym = matches[0]
    require(sym.binding == 1 and sym.kind == 2 and 0 < sym.section < len(elf.sections) and
            sym.size > 0, "SDK transport executable symbol: " + name)
    width = max(1, sym.size)
    sec = elf.sections[sym.section]
    require(sec.kind == 1 and sec.flags & 6 == 6 and sec.addr <= sym.value and
            sym.value + width <= sec.addr + sec.size and
            any(addr <= sym.value and sym.value + width <= addr + size and
                off + sym.value - addr == sec.offset + sym.value - sec.addr
                for off, addr, size in elf.loads), "SDK transport linked executable range: " + name)
    return sym


def map_member(text, sym, archive, member, build):
    marker = "Linker script and memory map"
    require(text.count(marker) == 1, "SDK transport final GNU map marker")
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
    require(len(found) == 1, "SDK transport exact map member/range: " + sym.name)
    return found[0]


def pointer_witness(obj, main):
    seen = {}
    literal = {i for i, s in enumerate(obj.sections) if s.name == ".literal.app_main"}
    require(len(literal) <= 1, "SDK transport entry literal ambiguity")
    for name in LINK_SYMBOLS:
        indices = [i for i, s in enumerate(obj.symbols) if s.name == name]
        require(len(indices) == 1 and obj.symbols[indices[0]].binding == 1 and
                obj.symbols[indices[0]].section == 0, "SDK transport direct undefined witness: " + name)
        rows = []
        for r in obj.relocations:
            if r.symbol != indices[0] or not r.kind:
                continue
            if r.section in literal:
                require(any(x.kind and x.section == main.section and obj.symbols[x.symbol].section == r.section
                            for x in obj.relocations), "SDK transport literal lacks code section reference")
            elif r.section != main.section:
                continue
            rows.append({"section": obj.sections[r.section].name, "offset": r.offset, "type": r.kind})
        require(rows, "SDK transport entry pointer relocation missing: " + name)
        seen[name] = rows
    return seen


def inspect_outputs(root, sdk, build):
    names = ["compile_commands.json", "sdkconfig", PROJECT + ".elf", PROJECT + ".map",
             PROJECT + ".bin", "partition_table/partition-table.bin"]
    raw = {name: read_local(build, name, MAX_DB if name == "compile_commands.json" else MAX_ARTIFACT)
           for name in names}
    low, high = check_config(raw["sdkconfig"])
    compile_info = inspect_compile_db(raw["compile_commands.json"], root, sdk, build)
    objects = {key: val["object"] for key, val in compile_info["selected_rows"].items()}
    for rel in objects.values():
        raw[rel] = read_local(build, rel, MAX_ARTIFACT)
    obj = NativeELF(raw[objects[MAIN_SOURCE]], 1)
    main = obj.function("app_main")
    witness = pointer_witness(obj, main)
    linked = NativeELF(raw[PROJECT + ".elf"], 2)
    map_text = raw[PROJECT + ".map"].decode("utf-8")
    report = {"app_main": map_member(map_text, linked_function(linked, "app_main"),
                                     "esp-idf/main/libmain.a", "sdk_transport_qualification.cpp.obj", build)}
    for name, src in LINK_SYMBOLS.items():
        report[name] = map_member(map_text, linked_function(linked, name),
                                  SDK_ARCHIVES[src], Path(src).name + ".obj", build)
    image = verify_image(raw[PROJECT + ".bin"], "esp32", low, high, verify_elf(raw[PROJECT + ".elf"], "esp32"))
    part = verify_partitions(raw["partition_table/partition-table.bin"],
                             read_local(root, "docs/research/DUAL_PARTITIONS_CANDIDATE.csv", 1024 * 1024))
    hashes = {name: sha(data) for name, data in raw.items()}
    for name, before in raw.items():
        require(read_local(build, name, MAX_DB if name == "compile_commands.json" else MAX_ARTIFACT) == before,
                "SDK transport build outputs changed during audit")
    return {"compile": compile_info, "linked_symbol_owners": report,
            "entry_pointer_section_relocations": witness, "image": image, "partitions": part,
            "output_sha256": hashes,
            "first_party_undefined_symbols": obj.undefined_names()}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", required=True, type=Path, help="fresh absolute esp32 build directory")
    args = parser.parse_args(argv)
    try:
        require(sys.platform == "linux", "Linux host required (use inside WSL)")
        require(args.output.is_absolute(), "absolute output required")
        os.environ["GIT_OPTIONAL_LOCKS"] = "0"
        os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
        sdk_value = os.environ.get("IDF_PATH")
        require(sdk_value, "active verified SDK required (IDF_PATH)")
        sdk = Path(sdk_value).resolve(strict=True)
        require(not os.path.lexists(args.output), "SDK transport output already exists")
        out = args.output.parent.resolve(strict=True) / args.output.name
        check_paths(ROOT, sdk, out)
        require((sdk / "tools/idf.py").is_file() and (sdk / "tools/cmake/project.cmake").is_file(), "SDK files missing")
        source_id, sdk_id = verify_checkout(ROOT, args.source_commit), sdk_identity(sdk)
        out.mkdir(exist_ok=False)
        command = [sys.executable, str(sdk / "tools/idf.py"), "-G", "Ninja", "-C", str(ROOT / PROJECT_PATH),
                   "-B", str(out), "-DLUMA_BUILD_MODE=sdk-transport-qualification", "-DIDF_TARGET=esp32",
                   "-DSDKCONFIG=" + str(out / "sdkconfig"), "build"]
        env = dict(os.environ, IDF_COMPONENT_MANAGER="0", PYTHONDONTWRITEBYTECODE="1")
        print("SDK transport non-product compile/link, no managed downloads, connection, credentials or flash", flush=True)
        print(command, flush=True)
        result = subprocess.run(command, check=False, env=env).returncode
        if result:
            return result
        report = inspect_outputs(ROOT, sdk, out)
        require(verify_checkout(ROOT, args.source_commit) == source_id and sdk_identity(sdk) == sdk_id,
                "checkout changed during SDK transport qualification")
        receipt = {"schema": 1, "kind": "sdk-transport-qualification-compile-link-only", "status": "PASS", "target": "esp32",
                   "source_checkout": source_id, "sdk_checkout": sdk_id,
                   "managed_component_manager": "disabled", **report,
                   "tls_psa_runtime": "NOT RUN", "websocket_runtime": "NOT RUN",
                   "authentication_authorization": "NOT RUN", "certificate_hostname_time_policy_runtime": "NOT RUN",
                   "credentials_provisioning": "NOT RUN", "network_interoperability": "NOT RUN",
                   "product_composition": "NOT RUN", "security_release_approval": "NOT RUN",
                   "elf_bin_content_equivalence": "NOT ATTESTED", "physical": "NOT RUN", "flash_authorized": False}
        with (out / "sdk_transport_qualification.json").open("x", encoding="utf-8") as stream:
            json.dump(receipt, stream, indent=2, sort_keys=True)
            stream.write("\n")
        print(json.dumps({"status": "PASS", "receipt": str(out / "sdk_transport_qualification.json"),
                          "runtime": "NOT RUN", "physical": "NOT RUN"}), flush=True)
        return 0
    except (Rejected, OSError, ValueError, KeyError, TypeError, AttributeError, UnicodeError,
            struct.error, subprocess.SubprocessError) as exc:
        print(f"SDK transport qualification rejected: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
