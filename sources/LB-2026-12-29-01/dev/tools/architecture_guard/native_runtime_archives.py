#!/usr/bin/env python3
"""Read-only archive provenance of observed Xtensa runtime inputs to an ESP32 map.

The canonical qualification build has already happened. Do not execute Ninja,
the compiler, the linker or an image; compare only bounded regular files with
members of the pinned existing toolchain cache. A LOAD is not a member-use
claim; an input-section map row is not instruction or runtime evidence.
"""
import argparse
import json
import os
from pathlib import Path, PurePosixPath
import platform
import re
import struct
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audit_qualification import PROJECT, read_local, sha, strict_json, verify_config
from native_dependencies import audit as audit_dependencies
from audit_toolchain_packages import (
    SDK_COMMIT, MANIFEST_BLOB, XTENSA_SUPPORT_VERSION, MAX_MANIFEST_BYTES,
    local_path, validate_manifest, package_specs, inspect_package, regular_digest,
)

SDK_TREE = "798452144f9675ca32cd3700eac2f0b961da279a"
DRIVER = "xtensa-esp-elf/bin/xtensa-esp32-elf-g++"
MAX_MAP = 64 * 1024 * 1024
MAX_ROWS = 500_000
MAX_ARCHIVES = 32
MAX_ALIASES = 128
MAX_OWNERS = 20_000
RUNTIME_BASENAMES = frozenset(("libgcc.a", "libgcc_eh.a", "libc.a", "libc_nano.a",
                               "libstdc++.a", "libstdc++_nano.a", "libsupc++.a",
                               "libm.a", "libatomic.a", "libg.a", "libnosys.a"))
MAP_START = "Linker script and memory map"
MAP_END = "Cross Reference Table"
PATH_COMPONENT = re.compile(r"[A-Za-z0-9_.+@=-]+")
LOAD = re.compile(r"[ \t]*LOAD[ \t]+([^ \t]+\.a)[ \t]*")
OWNER = re.compile(r"[ \t]+(?:(\.[^ \t]+|COMMON)[ \t]+)?"
                   r"(0x[0-9a-fA-F]+)[ \t]+(0x[0-9a-fA-F]+)[ \t]+"
                   r"([^ \t]+\.a)\(([^()\s]+)\)[ \t]*")
SECTION = re.compile(r"[ \t]+(?:\.[^ \t]+|COMMON)[ \t]*")
RUNTIME_TOKEN = re.compile(r"(?:^|[/\\\s\"'])(?:" + "|".join(map(re.escape, sorted(RUNTIME_BASENAMES))) +
                           r")(?=$|[\s(\"'])")
OWNER_HINT = re.compile(r"[ \t]+(?:(?:\.[^ \t]+|COMMON)[ \t]+)?0x[0-9a-fA-F]+[ \t]+[^ \t]+[ \t]+.*\.a\(")


class Rejected(ValueError):
    pass


def require(test, reason):
    if not test:
        raise Rejected(reason)


def normalized_reference(value, install):
    """Classify a map token, preserving GNU's internal .. path spellings.

    Return normalized path relative to the exact install root or None for an
    unrelated path. No filesystem access occurs here. Refuse root escape.
    """
    require(install.startswith("/") and not install.endswith("/"), "install POSIX root shape")
    require(0 < len(value) <= 4096, "map archive path length")
    prefix = install + "/"
    if not value.startswith(prefix):
        return None
    parts = value[len(prefix):].split("/")
    stack = []
    for part in parts:
        require(part and PATH_COMPONENT.fullmatch(part), "unsafe map archive path component")
        if part == ".":
            continue
        if part == "..":
            require(stack, "map archive path escapes exact install root")
            stack.pop()
        else:
            stack.append(part)
    require(stack and stack[-1].endswith(".a"), "map archive suffix")
    return "/".join(stack)


def observe_map(raw, install):
    require(0 < len(raw) <= MAX_MAP, "map size")
    lines = raw.decode("utf-8", errors="strict").splitlines()
    require(len(lines) <= MAX_ROWS, "map row limit")
    starts = [i for i, line in enumerate(lines) if line.strip() == MAP_START]
    require(len(starts) == 1, "unique GNU memory-map boundary required")
    start = starts[0] + 1
    ends = [i for i in range(start, len(lines)) if lines[i].strip() == MAP_END]
    require(len(ends) <= 1, "ambiguous GNU map cross-reference boundary")
    stop = ends[0] if ends else len(lines)
    records = {}
    unresolved = set()
    owners = aliases = 0

    def observe(path, member=None, address=0):
        nonlocal aliases, owners
        rel = normalized_reference(path, install)
        if rel is None:
            # Unrelated SDK/build archives are outside this selected toolchain
            # audit. If a standard runtime basename is observed elsewhere,
            # record it as incomplete rather than guessing its real location.
            if PurePosixPath(path).name in RUNTIME_BASENAMES:
                unresolved.add(path)
                require(len(unresolved) <= MAX_ARCHIVES, "unresolved map archive count")
            return
        if rel not in records:
            require(len(records) < MAX_ARCHIVES, "map archive count")
            records[rel] = {"map_aliases": set(), "load_rows": 0,
                            "nonzero_input_section_rows": 0,
                            "nonzero_address_input_section_rows": 0, "member_names": set()}
        rec = records[rel]
        if path not in rec["map_aliases"]:
            aliases += 1
            require(aliases <= MAX_ALIASES, "map archive alias count")
            rec["map_aliases"].add(path)
        if member is None:
            rec["load_rows"] += 1
        else:
            owners += 1
            require(owners <= MAX_OWNERS and 0 < len(member) <= 4096 and
                    not any(ord(c) < 32 or ord(c) == 127 for c in member), "map member count/name")
            rec["nonzero_input_section_rows"] += 1
            rec["nonzero_address_input_section_rows"] += bool(address)
            rec["member_names"].add(member)

    # Observe only the exact canonical GNU LOAD and input ownership shapes.
    # A wrapped address/size/owner line needs a preceding input-section name.
    # Discarded sections, archive-inclusion prelude and cross references do not
    # count, nor do zero-size input sections.
    for i in range(start, stop):
        line = lines[i]
        if m := LOAD.fullmatch(line):
            observe(m[1])
        elif m := OWNER.fullmatch(line):
            section, address, size, path, member = m.groups()
            if section is None and (i == start or not SECTION.fullmatch(lines[i - 1])):
                # The row is not a supported input-section ownership form.
                if int(size, 16) > 0 and (normalized_reference(path, install) is not None or
                                          PurePosixPath(path).name in RUNTIME_BASENAMES):
                    raise Rejected("runtime archive ownership row missing input-section name")
                continue
            if int(size, 16) > 0:
                observe(path, member, int(address, 16))
        elif ((line.lstrip().startswith("LOAD ") or line.lstrip().startswith("LOAD\t")) and
              ((install + "/" in line and re.search(r"\.a(?=$|[\s\"'])", line)) or
               RUNTIME_TOKEN.search(line))):
            # Quoted/space-bearing or otherwise unsupported runtime LOAD paths
            # must not disappear as an innocent ignored line.
            raise Rejected("unsupported runtime archive LOAD row")
        elif OWNER_HINT.match(line) and (install + "/" in line or RUNTIME_TOKEN.search(line)):
            raise Rejected("unsupported runtime archive ownership row")
    return {"archives": {rel: {**rec, "map_aliases": sorted(rec["map_aliases"]),
                               "member_names": sorted(rec["member_names"])}
                         for rel, rec in sorted(records.items())},
            "unresolved_standard_runtime_references": sorted(unresolved)}


def representative(observed):
    rows = observed["archives"]
    libc = [p for p in rows if PurePosixPath(p).name == "libc.a" and "picolibc" in PurePosixPath(p).parts]
    gcc = [p for p in rows if PurePosixPath(p).name == "libgcc.a"]
    libc_owned = sum(rows[p]["nonzero_address_input_section_rows"] for p in libc)
    gcc_owned = sum(rows[p]["nonzero_address_input_section_rows"] for p in gcc)
    owned = libc_owned + gcc_owned
    return {"picolibc_libc_visible": bool(libc), "libgcc_visible": bool(gcc),
            "picolibc_libc_paths": libc, "libgcc_paths": gcc,
            "picolibc_libc_nonzero_address_owned_rows": libc_owned,
            "libgcc_nonzero_address_owned_rows": gcc_owned,
            "representative_nonzero_address_owned_rows": owned,
            "status": "PASS" if libc and gcc and owned and not observed["unresolved_standard_runtime_references"]
                      else "INCOMPLETE_OR_FAIL"}


def verify_alias(install, value, rel):
    # Permit internal GNU .. path aliases only along real in-root directory
    # components, never symlink traversal or a path outside the install root.
    spelling = value[len(install.as_posix()) + 1:].split("/")
    cursor = install
    for i, part in enumerate(spelling):
        if part == ".":
            continue
        if part == "..":
            require(cursor != install, "map alias escapes install root")
            cursor = cursor.parent
            continue
        cursor /= part
        if i + 1 < len(spelling):
            require(not cursor.is_symlink() and cursor.is_dir(), "map alias traverses missing/symlink directory")
    require(cursor == install / rel, "map alias normalized path mismatch")
    return local_path(install, rel, allow_leaf_symlink=True)


def bind_archive_matches(observed, package, compile_digest):
    selections = package["selected_files"]
    require(set(selections) == set(observed["archives"]) | {DRIVER}, "archive observation inventory mismatch")
    passed = (package["archive"]["status"] == "MATCH" and package["selected_archive_read"] == "PASS" and
              package["installed_version_directory"] == "PRESENT")
    matches = {}
    for path, selected in selections.items():
        matches[path] = (selected["status"] == "MATCH" and selected.get("archive_member_status") == "PRESENT" and
                         selected.get("installed_resolved_relative") in (path, selected.get("archive_member")))
    driver = matches[DRIVER] and selections[DRIVER].get("installed_sha256") == compile_digest
    return {"driver_receipt_archive_binding": "PASS" if driver else "INCOMPLETE_OR_FAIL",
            "matched_archive_paths": sum(matches[p] for p in observed["archives"]),
            "observed_archive_paths": len(observed["archives"]),
            "path_and_bytes_status": {p: "MATCH" if matches[p] else "INCOMPLETE_OR_FAIL" for p in sorted(matches)},
            "status": "PASS" if passed and driver and all(matches.values()) else "INCOMPLETE_OR_FAIL"}


def audit(root, build, sdk, tools_root, commit):
    root, build, sdk, tools_root = (p.resolve(strict=True) for p in (root, build, sdk, tools_root))
    require(all(p.is_dir() for p in (root, build, sdk, tools_root)), "expected existing roots")
    require(all(not a.is_relative_to(b) and not b.is_relative_to(a)
                for a, b in ((tools_root, root), (tools_root, build), (sdk, build), (sdk, root))),
            "overlapping evidence roots")
    flat = audit_dependencies(root, build, commit)
    receipt_raw = read_local(build, "qualification_audit.json", 1024 * 1024)
    require(sha(receipt_raw) == flat["sha256"]["qualification_audit.json"], "receipt digest mismatch")
    receipt = strict_json(receipt_raw)
    require(receipt["sdk_checkout"]["commit"] == SDK_COMMIT and
            receipt["sdk_checkout"]["tree"] == SDK_TREE, "pinned SDK receipt identity")
    map_name = PROJECT + ".map"
    map_raw = read_local(build, map_name, MAX_MAP)
    elf_name = PROJECT + ".elf"
    elf = read_local(build, elf_name, 64 * 1024 * 1024)
    ldflags = read_local(build, "toolchain/ldflags", 1024 * 1024, allow_empty=True)
    config = read_local(build, "sdkconfig", 1024 * 1024)
    artifacts = {map_name: sha(map_raw), elf_name: sha(elf), "toolchain/ldflags": sha(ldflags),
                 "sdkconfig": sha(config)}
    require(all(receipt["sha256"][name] == digest for name, digest in artifacts.items()),
            "canonical linked artifact digest mismatch")
    # Existing canonical Picolibc target only. An alternate libc profile
    # may not satisfy this audit by merely reusing the old receipt shape.
    revision, max_revision = verify_config(config, "esp32")
    require(revision == receipt["resolved_min_revision"] and max_revision == receipt["resolved_max_revision"],
            "canonical Picolibc configuration/revision mismatch")
    manifest_path = local_path(sdk, "tools/tools.json")
    require(manifest_path.is_file(), "expected regular SDK manifest")
    with manifest_path.open("rb") as stream:
        manifest = stream.read(MAX_MANIFEST_BYTES + 1)
    spec = package_specs(validate_manifest(manifest))["xtensa-esp-elf"]
    require(spec["version"] == XTENSA_SUPPORT_VERSION and spec["strip"] == 0, "unsupported pinned package")
    install = local_path(tools_root, "tools/xtensa-esp-elf/" + spec["version"])
    compiler, = receipt["compile"]["compiler_sha256"].items()
    driver_path, driver_digest = compiler
    require(str(local_path(install, DRIVER, allow_leaf_symlink=True)) == driver_path and
            regular_digest(Path(driver_path))[0] == driver_digest, "compiler receipt does not bind pinned driver path")
    observed = observe_map(map_raw, install.as_posix())
    representation = representative(observed)
    for rel, record in observed["archives"].items():
        require(all(verify_alias(install, alias, rel) == local_path(install, rel, allow_leaf_symlink=True)
                    for alias in record["map_aliases"]), "map archive alias does not bind pinned file")
    package = inspect_package(tools_root, spec, tuple(observed["archives"]) + (DRIVER,), allow_absent=True)
    binding = bind_archive_matches(observed, package, driver_digest)
    status = "PASS" if representation["status"] == binding["status"] == "PASS" else "INCOMPLETE_OR_FAIL"
    require(read_local(build, map_name, MAX_MAP) == map_raw and
            sha(read_local(build, elf_name, 64 * 1024 * 1024)) == artifacts[elf_name] and
            sha(read_local(build, "toolchain/ldflags", 1024 * 1024, allow_empty=True)) == artifacts["toolchain/ldflags"] and
            read_local(build, "sdkconfig", 1024 * 1024) == config and
            read_local(build, "qualification_audit.json", 1024 * 1024) == receipt_raw and
            audit_dependencies(root, build, commit) == flat and
            regular_digest(manifest_path, MAX_MANIFEST_BYTES)[0] == sha(manifest), "linked evidence inputs changed")
    for rel, row in package["selected_files"].items():
        if binding["path_and_bytes_status"][rel] == "MATCH":
            require(regular_digest(local_path(install, rel, allow_leaf_symlink=True)) ==
                    (row["installed_sha256"], row["installed_bytes"]), "matched installed archive/driver changed")
    require(all(verify_alias(install, alias, rel) == local_path(install, rel, allow_leaf_symlink=True)
                for rel, record in observed["archives"].items() for alias in record["map_aliases"]),
            "map archive alias changed during audit")
    if package["archive"]["status"] == "MATCH":
        require(regular_digest(local_path(tools_root, "dist/" + spec["file"]), spec["bytes"]) ==
                (spec["sha256"], spec["bytes"]), "matched pinned cache archive changed")
    return {"schema": 1, "kind": "native-qualification-observed-runtime-archive-provenance", "target": "esp32",
            "source_commit": commit, "source_tree": flat["source_tree"], "sdk_commit": SDK_COMMIT,
            "sdk_tree": SDK_TREE, "manifest_git_blob": MANIFEST_BLOB, "manifest_sha256": sha(manifest),
            "sha256": {**flat["sha256"], **artifacts}, "status": status,
            "representation": representation, "map_observation": observed, "package": package,
            "archive_binding": binding, "complete_link_inputs": "NOT ATTESTED",
            "archive_member_bytes_or_symbol_implementation": "NOT ATTESTED",
            "tool_execution": "NOT ATTESTED", "complete_installed_tree_and_package_lock": "NOT RUN",
            "runtime_abi_or_newlib_equivalence": "NOT ATTESTED", "product_qualification": "NOT RUN",
            "physical": "NOT RUN", "flash_authorized": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("root", "build", "sdk"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--tools-root", type=Path,
                        default=Path(os.environ.get("IDF_TOOLS_PATH", "~/.espressif")).expanduser())
    parser.add_argument("--source-commit", required=True)
    args = parser.parse_args()
    try:
        require(sys.platform.startswith("linux") and platform.machine().lower() in ("x86_64", "amd64"),
                "only linux-amd64 native archive candidate supported")
        report = audit(args.root, args.build, args.sdk, args.tools_root, args.source_commit)
        print(json.dumps(report, indent=2, sort_keys=True))
        return 0 if report["status"] == "PASS" else 1
    except (ValueError, OSError, KeyError, TypeError, AttributeError, RuntimeError, struct.error) as exc:
        print(json.dumps({"schema": 1, "status": "INCOMPLETE_OR_FAIL", "reason": str(exc)}))
        return 1


if __name__ == "__main__":
    sys.exit(main())
