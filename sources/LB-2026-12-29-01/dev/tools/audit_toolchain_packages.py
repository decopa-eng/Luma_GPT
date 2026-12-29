#!/usr/bin/env python3
"""Read-only, partial ESP-IDF 6.1.1 package/cache provenance audit.

No tool execution, installation, downloads, extraction, target/board access or
release promotion. Observes archive hashes and selected installed file bytes.
This is not a full installed-tree lock, SBOM, ABI or execution attestation.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import platform
import posixpath
import re
import shutil
import stat
import sys
import tarfile
from urllib.parse import urlsplit
import zipfile


SDK_COMMIT = "051e4c4eb20346e043cdd47bc388fde75ff8af63"
MANIFEST_BLOB = "cb3c9af548a60af831b01b6032d7e3e87b5e97bc"
PLATFORM = "linux-amd64"
TARGET = "esp32"
REQUIRED = frozenset(("xtensa-esp-elf-gdb", "xtensa-esp-elf", "esp32ulp-elf",
                      "openocd-esp32", "esp-rom-elfs", "esp-clangd"))
OPTIONAL = frozenset(("cmake", "ninja"))
SELECTED_FILES = {
    "xtensa-esp-elf": ("xtensa-esp-elf/bin/xtensa-esp32-elf-gcc",
                       "xtensa-esp-elf/bin/xtensa-esp32-elf-g++"),
    "cmake": ("bin/cmake",),
    "ninja": ("ninja",),
}
MAX_SELECTED_BYTES = 128 * 1024 * 1024
MAX_MEMBERS = 250_000
MAX_ARCHIVE_EXPANDED_BYTES = 8 * 1024 * 1024 * 1024
MAX_MANIFEST_BYTES = 4 * 1024 * 1024

# Extra candidate paths from the pinned generic Xtensa GCC configuration and
# the per-chip wrapper installation script. The published build description
# does not attest the contents of a particular installed/cache archive. Report
# absent paths individually rather than infer a file from its basename.
XTENSA_SUPPORT_VERSION = "esp-15.2.0_20251204"
XTENSA_SUPPORT_SOURCE = {
    "crosstool_ng_commit": "754c9fcbd9c7fbcbd7aad940c61e71d982442e0d",
    "sample_crosstool_config_blob": "c1214b3f11aca9e8e4aaaadbbb33ec053b3b3d40",
    "xtensa_wrapper_install_script_blob": "e20042e94762d7126fbc00d6f318c288eb07f69e",
    "sdk_toolchain_esp32_cmake_blob": "8c1e461e2e45dfbebb6fa26b1173abf111543520",
}
XTENSA_BINUTILS = ("as", "ld", "objcopy", "objdump", "ar", "ranlib")
XTENSA_SUPPORT_GROUPS = {
    "generic_drivers": tuple("xtensa-esp-elf/bin/xtensa-esp-elf-" + tool for tool in ("gcc", "g++")),
    "generic_binutils": tuple("xtensa-esp-elf/bin/xtensa-esp-elf-" + tool for tool in XTENSA_BINUTILS),
    "esp32_binutils_wrappers": tuple("xtensa-esp-elf/bin/xtensa-esp32-elf-" + tool for tool in XTENSA_BINUTILS),
    "gcc_libexec": tuple("xtensa-esp-elf/libexec/gcc/xtensa-esp-elf/15.2.0/" + tool
                         for tool in ("cc1", "cc1plus", "collect2")),
    "target_bin": tuple("xtensa-esp-elf/xtensa-esp-elf/bin/" + tool for tool in ("as", "ld")),
}


class Rejected(ValueError):
    pass


def require(condition, message):
    if not condition:
        raise Rejected(message)


def digest_bytes(raw):
    return hashlib.sha256(raw).hexdigest()


def digest_stream(stream, expected_bytes):
    """Hash exactly the previously checked byte count, not a growing stream."""
    h = hashlib.sha256()
    remaining = expected_bytes
    while remaining:
        chunk = stream.read(min(remaining, 1024 * 1024))
        require(chunk, "file shorter than declared size")
        h.update(chunk)
        remaining -= len(chunk)
    require(not stream.read(1), "file longer than declared size")
    return h.hexdigest()


def blob_id(raw):
    return hashlib.sha1(f"blob {len(raw)}\0".encode("ascii") + raw).hexdigest()


def validate_manifest(raw):
    require(len(raw) <= MAX_MANIFEST_BYTES, "oversized SDK manifest")
    require(blob_id(raw) == MANIFEST_BLOB, "SDK tools.json exact Git blob mismatch")
    data = json.loads(raw)
    require(data["version"] == 3, "unsupported SDK tools manifest version")
    return data


def package_specs(manifest):
    specs = {}
    selected = [tool for tool in manifest["tools"]
                if (tool["install"] == "always" and
                    (TARGET in tool["supported_targets"] or "all" in tool["supported_targets"]))
                or tool["name"] in OPTIONAL]
    for tool in selected:
        name = tool["name"]
        require(name not in specs, "duplicate selected tool name")
        recommended = [v for v in tool["versions"] if v["status"] == "recommended"]
        require(len(recommended) == 1, "missing or ambiguous recommended version")
        version = recommended[0]
        entry = version.get(PLATFORM, version.get("any"))
        require(isinstance(entry, dict), "missing platform archive")
        filename = entry.get("rename_dist", PurePosixPath(urlsplit(entry["url"]).path).name)
        require(all(re.fullmatch(r"[A-Za-z0-9_.+-]+", x) and x not in (".", "..")
                    for x in (name, version["name"], filename)), "unsafe package path segment")
        require(type(entry["size"]) is int and entry["size"] > 0 and
                re.fullmatch(r"[a-f0-9]{64}", entry["sha256"]), "invalid expected archive identity")
        strip = tool.get("strip_container_dirs", 0)
        require(type(strip) is int and strip in (0, 1), "unsupported container stripping")
        specs[name] = {"name": name, "version": version["name"], "file": filename,
                       "bytes": entry["size"], "sha256": entry["sha256"], "strip": strip,
                       "required": name not in OPTIONAL}
    require(set(specs) == REQUIRED | OPTIONAL, "active ESP32 package set differs from pinned manifest")
    return specs


def local_path(root, relative, *, allow_leaf_symlink=False):
    """Resolve an existing in-root path. Reject other symlink traversal."""
    parts = PurePosixPath(relative).parts
    require(parts and all(x not in (".", "..", "/") and "\\" not in x and ":" not in x
                          for x in parts), "unsafe local path")
    cursor = root
    for index, part in enumerate(parts):
        cursor /= part
        if cursor.is_symlink():
            require(allow_leaf_symlink and index == len(parts) - 1, "unexpected local symlink")
    resolved = cursor.resolve(strict=True)
    require(resolved.is_relative_to(root), "local path escaped selected root")
    return resolved


def regular_digest(path, limit=MAX_SELECTED_BYTES):
    with path.open("rb") as stream:
        before = os.fstat(stream.fileno())
        require(stat.S_ISREG(before.st_mode) and before.st_size <= limit,
                "expected bounded regular file")
        digest = digest_stream(stream, before.st_size)
        after = os.fstat(stream.fileno())
        require((before.st_size, before.st_mtime_ns) == (after.st_size, after.st_mtime_ns),
                "file changed during hash")
        return digest, before.st_size


def archive_name(name):
    require(isinstance(name, str) and not name.startswith("/") and "\\" not in name
            and ":" not in name and "\0" not in name and len(name) <= 4096, "unsafe archive name")
    parts = PurePosixPath(name).parts
    require(".." not in parts, "archive traversal name")
    return "/".join(parts)


def archive_prefix(names, strip):
    if not strip:
        return ""
    containers = {name.split("/", 1)[0] for name in names if name}
    require(len(containers) == 1, "ambiguous archive container")
    return next(iter(containers)) + "/"


def tar_selected(stream, wanted, strip, *, allow_absent=False):
    with tarfile.open(fileobj=stream, mode="r:*") as tar:
        members = {}
        expanded_bytes = 0
        for i, member in enumerate(tar, 1):
            require(i <= MAX_MEMBERS, "archive member limit")
            require(member.size >= 0, "negative archive member size")
            expanded_bytes += member.size
            require(expanded_bytes <= MAX_ARCHIVE_EXPANDED_BYTES, "archive expanded size limit")
            key = archive_name(member.name)
            if not key and member.isdir():
                continue
            require(key and (key not in members or (member.isdir() and members[key].isdir())),
                    "duplicate archive member")
            members[key] = member
        prefix = archive_prefix(members, strip)
        targets = {}
        for name in wanted:
            key = prefix + name
            if allow_absent and key not in members:
                # Only absence of the exact initial candidate is recoverable.
                # Invalid member types, link targets and traversal still fail.
                continue
            seen = set()
            while True:
                require(key not in seen and len(seen) < 32, "archive link cycle or depth")
                seen.add(key)
                require(key in members, "selected archive member absent: " + name)
                member = members[key]
                if member.isfile():
                    break
                require(member.issym() or member.islnk(), "selected archive member not a regular file/link")
                target = member.linkname
                require(target and len(target) <= 4096 and not target.startswith("/") and
                        "\\" not in target and ":" not in target and "\0" not in target,
                        "unsafe archive link target")
                key = posixpath.normpath(posixpath.join(posixpath.dirname(key), target)
                                         if member.issym() else target)
                require(key == archive_name(key) and key and key.startswith(prefix), "archive link escaped container")
            require(0 <= member.size <= MAX_SELECTED_BYTES, "selected archive file too large")
            targets[name] = key
        # A compressed archive was already scanned once for the member index.
        # Read distinct selected regular-file bodies in archive offset order,
        # avoiding repeated decompression seeks for out-of-order candidates or
        # links that select the same body. No extraction is written to disk.
        bodies = {}
        for key in sorted(set(targets.values()), key=lambda value: members[value].offset_data):
            member = members[key]
            with tar.extractfile(member) as data:
                bodies[key] = {"sha256": digest_stream(data, member.size), "bytes": member.size,
                               "archive_member": key}
        return {name: dict(bodies[key]) for name, key in targets.items()}


def zip_selected(stream, wanted, strip, *, allow_absent=False):
    with zipfile.ZipFile(stream) as archive:
        members = {}
        expanded_bytes = 0
        for i, member in enumerate(archive.infolist(), 1):
            require(i <= MAX_MEMBERS, "archive member limit")
            expanded_bytes += member.file_size
            require(expanded_bytes <= MAX_ARCHIVE_EXPANDED_BYTES, "archive expanded size limit")
            key = archive_name(member.filename)
            if not key and member.is_dir():
                continue
            require(key and key not in members, "duplicate archive member")
            members[key] = member
        prefix = archive_prefix(members, strip)
        found = {}
        for name in wanted:
            key = prefix + name
            if allow_absent and key not in members:
                continue
            require(key in members, "selected archive member absent: " + name)
            member = members[key]
            kind = stat.S_IFMT(member.external_attr >> 16)
            require(not member.is_dir() and kind in (0, stat.S_IFREG), "selected zip member is not a regular file")
            require(member.file_size <= MAX_SELECTED_BYTES, "selected archive file too large")
            with archive.open(member) as data:
                found[name] = {"sha256": digest_stream(data, member.file_size), "bytes": member.file_size,
                               "archive_member": key}
        return found


def inspect_package(root, spec, wanted=(), *, allow_absent=False):
    record = {"version": spec["version"], "required": spec["required"],
              "archive": {"filename": spec["file"], "expected_bytes": spec["bytes"],
                          "expected_sha256": spec["sha256"], "status": "NOT RUN"},
              "installed_version_directory": "NOT RUN", "selected_archive_read": "NOT RUN",
              "selected_files": {}}
    install = None
    try:
        install = local_path(root, "tools/" + spec["name"] + "/" + spec["version"])
        require(install.is_dir(), "installed version path is not a directory")
        record["installed_version_directory"] = "PRESENT"
    except FileNotFoundError:
        record["installed_version_directory"] = "MISSING"
    except (Rejected, OSError):
        record["installed_version_directory"] = "REJECTED"
    archived = {}
    try:
        cache = local_path(root, "dist/" + spec["file"])
        require(cache.is_file(), "archive not a regular file")
        with cache.open("rb") as stream:
            before = os.fstat(stream.fileno())
            require(stat.S_ISREG(before.st_mode), "archive not a regular file")
            record["archive"]["actual_bytes"] = before.st_size
            if before.st_size != spec["bytes"]:
                record["archive"]["status"] = "MISMATCH"
            else:
                actual = digest_stream(stream, before.st_size)
                record["archive"]["actual_sha256"] = actual
                record["archive"]["status"] = "MATCH" if actual == spec["sha256"] else "MISMATCH"
                if actual == spec["sha256"] and wanted:
                    stream.seek(0)
                    try:
                        archived = (zip_selected if spec["file"].endswith(".zip") else tar_selected)(
                            stream, wanted, spec["strip"], allow_absent=allow_absent)
                        record["selected_archive_read"] = "PASS"
                    except (Rejected, OSError, EOFError, RuntimeError, tarfile.TarError, zipfile.BadZipFile) as exc:
                        record["selected_archive_read"] = "REJECTED"
                        record["selected_archive_error"] = str(exc) if isinstance(exc, Rejected) else type(exc).__name__
            after = os.fstat(stream.fileno())
            require((before.st_size, before.st_mtime_ns) == (after.st_size, after.st_mtime_ns),
                    "archive changed during inspection")
    except FileNotFoundError:
        record["archive"]["status"] = "MISSING"
    except (Rejected, OSError, EOFError, RuntimeError, tarfile.TarError, zipfile.BadZipFile) as exc:
        record["archive"]["status"] = "REJECTED"
        record["archive"]["error"] = str(exc) if isinstance(exc, Rejected) else type(exc).__name__
    for name in wanted:
        observation = {"status": "NOT COMPARED"}
        if record["installed_version_directory"] == "PRESENT":
            try:
                path = local_path(install, name, allow_leaf_symlink=True)
                require(path.is_file(), "selected installed file is not a regular file")
                digest, size = regular_digest(path)
                observation = {"status": "NOT COMPARED", "installed_sha256": digest,
                               "installed_bytes": size, "installed_resolved_relative": path.relative_to(install).as_posix()}
                if record["archive"]["status"] == "MATCH" and name in archived:
                    observation.update({"archive_sha256": archived[name]["sha256"],
                                        "archive_bytes": archived[name]["bytes"],
                                        "archive_member": archived[name]["archive_member"]})
                    observation["status"] = ("MATCH" if digest == archived[name]["sha256"] and
                                             size == archived[name]["bytes"] else "MISMATCH")
            except FileNotFoundError:
                observation["status"] = "MISSING"
            except (Rejected, OSError) as exc:
                observation["status"] = "REJECTED"
                observation["error"] = str(exc) if isinstance(exc, Rejected) else type(exc).__name__
        if allow_absent:
            observation["archive_member_status"] = (
                "PRESENT" if name in archived else "MISSING"
            ) if record["archive"]["status"] == "MATCH" and record["selected_archive_read"] == "PASS" else "NOT ATTESTED"
        record["selected_files"][name] = observation
    return record


def path_observation(root, specs, records, package, name):
    """Hash PATH-selected file without invoking it, bind to compared package if possible."""
    found = shutil.which(PurePosixPath(name).name)
    if not found:
        return {"status": "MISSING"}
    try:
        resolved = Path(found).resolve(strict=True)
        require(resolved.is_file(), "PATH tool not a regular file")
        digest, size = regular_digest(resolved)
        expected = records[package]["selected_files"][name]
        install = root / "tools" / package / specs[package]["version"]
        relative = expected.get("installed_resolved_relative")
        matched = expected["status"] == "MATCH" and relative and resolved == install / relative
        return {"status": "ARCHIVE_MATCH" if matched and digest == expected["installed_sha256"] else "NOT BOUND",
                "sha256": digest, "bytes": size,
                "location": resolved.relative_to(root).as_posix() if resolved.is_relative_to(root) else "outside IDF tools root"}
    except (OSError, Rejected) as exc:
        return {"status": "REJECTED", "error": str(exc) if isinstance(exc, Rejected) else type(exc).__name__}


def xtensa_support_audit(root, spec):
    """Independent selected-file comparison, never a tool-selection/exec trace."""
    require(spec["name"] == "xtensa-esp-elf" and spec["version"] == XTENSA_SUPPORT_VERSION
            and spec["strip"] == 0, "unsupported Xtensa support profile")
    wanted = tuple(path for paths in XTENSA_SUPPORT_GROUPS.values() for path in paths)
    require(len(wanted) == len(set(wanted)), "duplicate Xtensa support path")
    part = inspect_package(root, spec, wanted, allow_absent=True)
    statuses = {}
    for path, observation in part["selected_files"].items():
        # For an archive regular file/hard link the installed lexical path may
        # remain the selected path. A resolved leaf symlink can only be bound
        # to that path or the archive-resolved member, never unrelated bytes.
        matched = (observation["status"] == "MATCH" and
                   observation.get("installed_resolved_relative") in
                   (path, observation.get("archive_member")))
        observation["selected_path_and_bytes"] = "MATCH" if matched else "INCOMPLETE_OR_FAIL"
        statuses[path] = matched
    groups = {name: {"candidate_count": len(paths),
                     "matched_count": sum(statuses[path] for path in paths),
                     "status": "PASS" if all(statuses[path] for path in paths) else "INCOMPLETE_OR_FAIL",
                     "candidate_paths": list(paths)} for name, paths in XTENSA_SUPPORT_GROUPS.items()}
    passed = (part["archive"]["status"] == "MATCH" and
              part["installed_version_directory"] == "PRESENT" and
              part["selected_archive_read"] == "PASS" and all(statuses.values()))
    return {"scope": "additional explicit Xtensa support-file archive/path/bytes comparison only",
            "source_description": XTENSA_SUPPORT_SOURCE, "package": part,
            "candidate_paths": len(wanted), "matched_paths": sum(statuses.values()), "groups": groups,
            "status": "PASS" if passed else "INCOMPLETE_OR_FAIL",
            "archive_member_absence_is_incomplete": True,
            "path_selection_and_execution": "NOT ATTESTED",
            "complete_installed_tree_and_link_topology": "NOT ATTESTED",
            "full_toolchain_package_lock": "NOT RUN"}


def audit(raw, root, *, include_xtensa_support=False):
    manifest = validate_manifest(raw)
    specs = package_specs(manifest)
    records = {name: inspect_package(root, spec, SELECTED_FILES.get(name, ()))
               for name, spec in sorted(specs.items())}
    active = {PurePosixPath(path).name: path_observation(root, specs, records, name, path)
              for name, paths in SELECTED_FILES.items() for path in paths}
    required_archives = all(records[name]["archive"]["status"] == "MATCH" for name in REQUIRED)
    required_dirs = all(records[name]["installed_version_directory"] == "PRESENT" for name in REQUIRED)
    selected_compilers = all(active[PurePosixPath(p).name]["status"] == "ARCHIVE_MATCH"
                             for p in SELECTED_FILES["xtensa-esp-elf"])
    result = {"schema": 1, "scope": "partial candidate cache and selected file provenance, not full toolchain lock",
            "sdk_candidate_commit": SDK_COMMIT, "manifest_git_blob": MANIFEST_BLOB,
            "manifest_sha256": digest_bytes(raw), "platform": PLATFORM, "target": TARGET,
            "packages": records, "path_selected": active,
            "required_archive_bytes": "PASS" if required_archives else "INCOMPLETE_OR_FAIL",
            "required_installed_version_directories": "PRESENT" if required_dirs else "INCOMPLETE_OR_FAIL",
            "selected_compiler_driver_bytes_and_path": "PASS" if selected_compilers else "INCOMPLETE_OR_FAIL",
            "partial_candidate_result": "PASS" if required_archives and required_dirs and selected_compilers else "INCOMPLETE_OR_FAIL",
            "toolchain_package_lock": "NOT RUN", "sdk_checkout_identity": "NOT ATTESTED IN THIS AUDIT",
            "installed_complete_tree_authenticity": "NOT ATTESTED", "component_sbom_abi_release": "NOT RUN",
            "hardware_or_tool_execution": "NOT RUN"}
    if include_xtensa_support:
        # Reverify the exact cache bytes independently from the original
        # driver check. The extra profile never changes that baseline status.
        result["xtensa_support_file_provenance"] = xtensa_support_audit(root, specs["xtensa-esp-elf"])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", required=True, type=Path, help="existing candidate SDK root")
    parser.add_argument("--tools-root", type=Path, default=Path(os.environ.get("IDF_TOOLS_PATH", "~/.espressif")).expanduser(),
                        help="existing IDF tools/cache root (no modification)")
    parser.add_argument("--xtensa-support", action="store_true",
                        help="also compare explicit support paths; inspect separate nested status (baseline exit code unchanged)")
    args = parser.parse_args()
    try:
        require(sys.platform.startswith("linux") and platform.machine().lower() in ("x86_64", "amd64"),
                "only linux-amd64 candidate is supported")
        sdk = args.sdk.resolve(strict=True)
        root = args.tools_root.resolve(strict=True)
        require(sdk.is_dir() and root.is_dir(), "expected existing SDK and tools directories")
        manifest = local_path(sdk, "tools/tools.json")
        require(manifest.is_file(), "missing SDK manifest")
        with manifest.open("rb") as stream:
            raw = stream.read(MAX_MANIFEST_BYTES + 1)
        result = audit(raw, root, include_xtensa_support=args.xtensa_support)
    except (Rejected, OSError, ValueError, KeyError, TypeError) as exc:
        print(json.dumps({"schema": 1, "partial_candidate_result": "REJECTED", "reason": str(exc) if isinstance(exc, Rejected) else type(exc).__name__}))
        return 2
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if result["partial_candidate_result"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
