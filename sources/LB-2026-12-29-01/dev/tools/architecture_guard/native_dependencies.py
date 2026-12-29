"""Read-only, flat first-party dependency inventory for native qualification.

Parse Ninja's version-4 little-endian dependency log from a trusted, fresh
local canonical qualification build. No Ninja/compiler invocation (Ninja can
repair a damaged deps log), no build, no artifact execution or device access.
This checks closure/inventory and file hashes, not direct include graph edges,
link reachability, template instantiation, artifact authenticity or release.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import struct
import sys

# Import the sibling structural auditor without writing a bytecode cache.
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audit_qualification import (Rejected, expand_sdk_response, read_local,
                                 require, sha, strict_json, verify_compiles)


SIGNATURE = b"# ninjadeps\n" + struct.pack("<I", 4)
MAX_LOG = 16 * 1024 * 1024
MAX_COMPILE_DB = 128 * 1024 * 1024  # same bound as the structural receipt auditor
MAX_RECORD = (1 << 19) - 1
MAX_RECORDS = 200_000
MAX_SOURCE = 2 * 1024 * 1024
MAX_COMPILER = 256 * 1024 * 1024
MAIN_OBJECT_DIR = Path("esp-idf/main/CMakeFiles/__idf_main.dir")
SOURCES = ("qualification_core.cpp", "qualification_main.cpp")
SDK_API_PROBE = Path("firmware/main/qualification_sdk_apis.inc")
SDK_ABI_PROBE = Path("firmware/main/qualification_sdk_abi.inc")
NATIVE_PROBES = (SDK_API_PROBE, SDK_ABI_PROBE)


def parse_dependencies(raw):
    """Return latest record per target; reject damage rather than repair it.

    Format verified against Ninja v1.12.1 src/deps_log.cc: path records are
    padded to 4 bytes with complemented sequential ID; high-bit size records
    contain an output ID, two 32-bit timestamp words and dependency IDs.
    """
    require(len(SIGNATURE) < len(raw) <= MAX_LOG and raw.startswith(SIGNATURE),
            "Ninja deps signature/version/length")
    nodes, names, records = [], set(), {}
    offset, record_count = len(SIGNATURE), 0
    while offset < len(raw):
        record_count += 1
        require(record_count <= MAX_RECORDS and offset + 4 <= len(raw),
                "Ninja deps record bound/truncation")
        tagged_size, = struct.unpack_from("<I", raw, offset)
        offset += 4
        size = tagged_size & 0x7fffffff
        require(0 < size <= MAX_RECORD and size % 4 == 0 and offset + size <= len(raw),
                "Ninja deps record size/truncation")
        payload = raw[offset:offset + size]
        offset += size
        if tagged_size >> 31:
            require(size >= 12, "Ninja deps dependency record size")
            output_id, low, high = struct.unpack_from("<III", payload)
            require(output_id < len(nodes), "Ninja deps unknown output ID")
            mtime = low | (high << 32)
            require(0 < mtime < 1 << 63, "Ninja deps invalid timestamp")
            ids = struct.unpack_from(f"<{(size - 12) // 4}I", payload, 12)
            require(all(i < len(nodes) for i in ids), "Ninja deps unknown dependency ID")
            records[nodes[output_id]] = (mtime, tuple(nodes[i] for i in ids))
        else:
            require(size >= 8, "Ninja deps path record size")
            checksum, = struct.unpack_from("<I", payload, size - 4)
            require(checksum == (~len(nodes) & 0xffffffff), "Ninja deps path ID checksum")
            padded = payload[:-4]
            path_bytes = padded.rstrip(b"\x00")
            require(0 < len(path_bytes) <= 4096 and len(padded) - len(path_bytes) <= 3 and
                    b"\x00" not in path_bytes, "Ninja deps path/padding")
            path = path_bytes.decode("utf-8", errors="strict")
            require(path not in names and not any(ord(c) < 32 or ord(c) == 127 for c in path),
                    "Ninja deps duplicate/control path")
            nodes.append(path)
            names.add(path)
    require(records, "Ninja deps records missing")
    return records


def header_inventory(root):
    public = sorted((root / "firmware/components").glob("*/include/**/*.hpp"))
    private = sorted((root / "firmware/main").glob("*.hpp"))
    require(public and private and all(p.is_file() and p.resolve(strict=True) == p
                                      for p in public + private), "native header inventory")
    headers = set(public + private)
    require(root / "firmware/main/qualification_portable_headers.hpp" in headers,
            "native probe header missing")
    return headers, len(public), len(private)


def native_probe_inventory(root):
    probes = set()
    for rel in NATIVE_PROBES:
        probe = root / rel
        if probe.exists() or probe.is_symlink():
            require(probe.is_file() and probe.resolve(strict=True) == probe,
                    "native SDK probe path")
            probes.add(probe)
    return probes


def first_party_objects(compile_db, root, build, hashes):
    objects = {}
    rows = strict_json(compile_db)
    require(isinstance(rows, list), "native compile database shape")
    for row in rows:
        require(isinstance(row, dict), "native compile database row")
        cwd = Path(row["directory"]).resolve(strict=True)
        declared_source = Path(os.path.abspath(cwd / row["file"]))
        source = declared_source.resolve()
        if declared_source.is_relative_to(root / "firmware") or source.is_relative_to(root / "firmware"):
            require(source == declared_source, "native compile source alias")
        if not source.is_relative_to(root / "firmware"):
            continue
        require(cwd == build and source.parent == root / "firmware/main" and
                source.name in SOURCES and source.name not in objects and
                source.is_file() and 0 < source.stat().st_size <= MAX_SOURCE,
                "native dependency compile source/working directory")
        argv = row.get("arguments") or shlex.split(row["command"])
        require(isinstance(argv, list) and argv and all(isinstance(a, str) for a in argv),
                "native compile arguments")
        argv = expand_sdk_response(argv, cwd, build, ("cxxflags",), hashes, "compile")
        compiler = Path(argv[0])
        require(compiler.is_absolute() and compiler.name in ("xtensa-esp32-elf-g++", "xtensa-esp32-elf-c++"),
                "native compiler identity")
        actual = compiler.resolve(strict=True)
        require(actual.is_file() and 0 < actual.stat().st_size <= MAX_COMPILER, "native compiler file/size")
        require(argv.count("-o") == 1 and argv.index("-o") + 1 < len(argv),
                "native dependency object output argument")
        relative = MAIN_OBJECT_DIR / (source.name + ".obj")
        target = build / relative
        require((cwd / argv[argv.index("-o") + 1]).resolve(strict=True) == target and
                target.resolve(strict=True) == target and target.is_file(), "native object output path")
        if "output" in row:
            require((cwd / row["output"]).resolve(strict=True) == target, "native compile output mismatch")
        objects[source.name] = (relative, source)
    require(set(objects) == set(SOURCES), "native dependency object inventory")
    return objects


def observe_object(root, build, records, relative, source, allowed, sdk_probes):
    target = build / relative
    keys = set((relative.as_posix(), str(target)))
    found = [records[k] for k in keys if k in records]
    require(len(found) == 1, "native object dependency record missing/ambiguous")
    mtime, dependencies = found[0]
    # Ninja v1.12.1 records the timestamp of the completed output itself.
    require(0 < target.stat().st_mtime_ns == mtime, "native object dependency record stale")
    first_party = set()
    is_entry = source.name == "qualification_main.cpp"
    native_only = set(sdk_probes) if is_entry else set()
    for item in dependencies:
        lexical = Path(os.path.abspath(build / item))
        path = lexical.resolve(strict=True)
        require(path.is_file(), "native dependency is not a file")
        if lexical.is_relative_to(root) or path.is_relative_to(root):
            require(lexical == path, "native first-party dependency path alias")
        if not path.is_relative_to(root):
            continue
        require(path == source or path in allowed or path in native_only,
                "unexpected first-party dependency: " + path.relative_to(root).as_posix())
        require(path not in first_party, "duplicate resolved first-party dependency")
        require(path.stat().st_mtime_ns <= mtime, "native first-party dependency newer than object")
        first_party.add(path)
    require(source in first_party, "native object primary source dependency missing")
    for probe in native_only:
        label = "API" if probe == root / SDK_API_PROBE else "ABI"
        require(probe in first_party, f"native SDK {label} probe dependency missing")
    covered = first_party - {source} - native_only
    if is_entry:
        require(covered == allowed, "native entry header dependency inventory mismatch")
    else:
        require(root / "firmware/main/qualification_core.hpp" in covered, "native core header dependency missing")
    return {"source": source.relative_to(root).as_posix(), "object": relative.as_posix(),
            "dependency_count": len(dependencies), "first_party_headers": len(covered),
            "headers": sorted(path.relative_to(root).as_posix() for path in covered),
            "native_sdk_api_probe_dependencies": [SDK_API_PROBE.as_posix()] if root / SDK_API_PROBE in native_only else [],
            "native_sdk_abi_probe_dependencies": [SDK_ABI_PROBE.as_posix()] if root / SDK_ABI_PROBE in native_only else []}


def audit(root, build, commit):
    root, build = root.resolve(strict=True), build.resolve(strict=True)
    require(root.is_dir() and build.is_dir() and build.name == "esp32" and
            not build.is_relative_to(root) and not root.is_relative_to(build), "native dependency roots")
    require(re.fullmatch(r"[0-9a-f]{40}", commit), "native dependency source commit")
    receipt_raw = read_local(build, "qualification_audit.json", 1024 * 1024)
    receipt = strict_json(receipt_raw)
    require(receipt["schema"] == 1 and receipt["kind"] == "qualification-output-structural-audit-only" and
            receipt["target"] == "esp32" and receipt["active_product_target"] is True and
            receipt["product_qualification"] == "NOT RUN" and receipt["reference_board_qualification"] == "NOT RUN" and
            receipt["flash_authorized"] is False and
            receipt["source_checkout"]["commit"] == commit and
            re.fullmatch(r"[0-9a-f]{40}", receipt["source_checkout"]["tree"]),
            "native dependency receipt identity")
    db = read_local(build, "compile_commands.json", MAX_COMPILE_DB)
    require(sha(db) == receipt["sha256"]["compile_commands.json"], "native dependency compile database hash mismatch")
    response_hashes = {}
    objects = first_party_objects(db, root, build, response_hashes)
    require(verify_compiles(db, "esp32", root, build=build, response_hashes=response_hashes) == receipt["compile"],
            "native dependency compiler/source hash mismatch")
    require("toolchain/cxxflags" in response_hashes and
            all(receipt["sha256"].get(k) == v for k, v in response_hashes.items()),
            "native dependency response file hash mismatch")
    raw = read_local(build, ".ninja_deps", MAX_LOG)
    records = parse_dependencies(raw)
    inventory, public, private = header_inventory(root)
    sdk_probes = native_probe_inventory(root)
    results = [observe_object(root, build, records, *objects[name], inventory, sdk_probes) for name in SOURCES]
    header_hashes = {rel: sha(read_local(root, rel, 2 * 1024 * 1024))
                     for rel in results[1]["headers"]}
    native_probe_hashes = {rel: sha(read_local(root, rel, MAX_SOURCE))
                           for rel in results[1]["native_sdk_api_probe_dependencies"]}
    abi_probe_hashes = {rel: sha(read_local(root, rel, MAX_SOURCE))
                        for rel in results[1]["native_sdk_abi_probe_dependencies"]}
    require(read_local(build, ".ninja_deps", MAX_LOG) == raw and
            read_local(build, "compile_commands.json", MAX_COMPILE_DB) == db and
            read_local(build, "qualification_audit.json", 1024 * 1024) == receipt_raw and
            native_probe_inventory(root) == sdk_probes and
            header_inventory(root) == (inventory, public, private) and
            all(sha(read_local(root, rel, MAX_SOURCE)) == digest for rel, digest in header_hashes.items()) and
            all(sha(read_local(root, rel, MAX_SOURCE)) == digest for rel, digest in native_probe_hashes.items()) and
            all(sha(read_local(root, rel, MAX_SOURCE)) == digest for rel, digest in abi_probe_hashes.items()) and
            all(sha(read_local(root, rel, MAX_SOURCE)) == digest for rel, digest in receipt["compile"]["source_sha256"].items()) and
            results == [observe_object(root, build, records, *objects[name], inventory, sdk_probes) for name in SOURCES] and
            all(sha(read_local(build, k, 1024 * 1024, allow_empty=True)) == v for k, v in response_hashes.items()),
            "native dependency inputs changed during audit")
    return {"kind": "native-qualification-flat-dependency-audit", "target": "esp32",
            "source_commit": commit, "source_tree": receipt["source_checkout"]["tree"],
            "public_headers": public, "app_private_headers_including_probe": private,
            "translation_units": results, "header_sha256": header_hashes,
            "native_sdk_api_probe_sha256": native_probe_hashes,
            "native_sdk_api_declaration_coverage": "NOT ATTESTED",
            "native_sdk_abi_probe_sha256": abi_probe_hashes,
            "native_sdk_abi_declaration_coverage": "NOT ATTESTED",
            "sha256": {"qualification_audit.json": sha(receipt_raw), "compile_commands.json": sha(db),
                       ".ninja_deps": sha(raw), **response_hashes},
            "direct_include_edges": "NOT RUN", "link_or_runtime_coverage": "NOT ATTESTED",
            "product_qualification": "NOT RUN", "flash_authorized": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--source-commit", required=True)
    args = parser.parse_args()
    print(json.dumps(audit(args.root, args.build, args.source_commit), sort_keys=True, indent=2))


if __name__ == "__main__":
    try:
        main()
    except (Rejected, OSError, ValueError, KeyError, TypeError, AttributeError, struct.error) as exc:
        print(f"native dependency audit FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
