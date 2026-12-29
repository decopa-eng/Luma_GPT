#!/usr/bin/env python3
"""Read-only audit of local qualification build outputs, not release attestation.

The caller supplies a trusted local build from the pinned SDK. No artifact is
executed or flashed. Hashes record bytes, not authenticity or reproducibility.
Unsupported artifact shapes fail closed; no implicit downgrade or fallback.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
PROJECT = "luma_qualification_not_product"
ECO7_BLOB = "e49badf07e08522066679d04793c252bc5ed5962"
PARTITION_BLOB = "2a15ed10c117b8bb3121b773546e9279099cd5e2"
MAX_IMAGE = 1559756  # necessary upper bound; signed/padded gate remains open
# ADR0080: one active target, two independently qualified physical boards.
# C3 remains an internal parser-regression profile, never an active CLI target.
REFERENCE_BOARD_REVISIONS = {"LUMA-DEV-01": 301, "LUMA-DEV-02": 300}
ACTIVE_TARGETS = ("esp32",)
OPTIMIZATION_FLAGS = {"size": "-Os", "performance": "-O2"}
PERFORMANCE_MARKER_NAME = "LUMA_QUALIFICATION_PERFORMANCE"
PERFORMANCE_MARKER = "-D" + PERFORMANCE_MARKER_NAME + "=1"
OPTIMIZATION_CONFIG = {"size": "CONFIG_COMPILER_OPTIMIZATION_SIZE",
                       "performance": "CONFIG_COMPILER_OPTIMIZATION_PERF"}
PROFILES = {
    "esp32": (0, 94, tuple(REFERENCE_BOARD_REVISIONS.values()), {300}),
    "esp32c3": (5, 243, (101,), {101}),
}
# Pinned IDF gen_esp32part.py: exact numeric type/subtype mapping for our CSV.
PART_TYPES = {"app": 0, "data": 1}
SUBTYPES = {("app", "ota_0"): 0x10, ("app", "ota_1"): 0x11,
            ("data", "ota"): 0, ("data", "phy"): 1, ("data", "nvs"): 2,
            ("data", "nvs_keys"): 4, ("data", "littlefs"): 0x83}


class Rejected(ValueError):
    pass


def require(condition, reason):
    if not condition:
        raise Rejected(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git_blob(data):
    return hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()


def read_local(root, rel, limit, *, allow_empty=False):
    """Reject symlink escapes and oversized/missing outputs before reading."""
    candidate = root / rel
    require(not Path(rel).is_absolute() and ".." not in Path(rel).parts, f"artifact path: {rel}")
    require(not any(p.is_symlink() for p in [candidate, *candidate.parents] if p.is_relative_to(root)), f"artifact path: {rel}")
    path = candidate.resolve(strict=True)
    require(path.is_relative_to(root) and path.is_file(), f"artifact path: {rel}")
    with path.open("rb") as stream:
        raw = stream.read(limit + 1)
    require((allow_empty or len(raw) > 0) and len(raw) <= limit, f"artifact size: {rel}")
    return raw


def strict_json(raw):
    def unique(pairs):
        out = {}
        for key, value in pairs:
            require(key not in out, "duplicate JSON key")
            out[key] = value
        return out
    return json.loads(raw, object_pairs_hook=unique)


def config_values(raw):
    result = {}
    for line in raw.decode("utf-8").splitlines():
        m = re.fullmatch(r"(CONFIG_[A-Z0-9_]+)=(.*)", line)
        off = re.fullmatch(r"# (CONFIG_[A-Z0-9_]+) is not set", line)
        if m or off:
            key = (m or off).group(1)
            require(key not in result, f"duplicate config: {key}")
            result[key] = m.group(2) if m else "n"
    return result


def verify_config(raw, target, *, libc="picolibc", optimization="size"):
    require(libc in ("picolibc", "newlib"), "unknown qualification libc profile")
    require(optimization in OPTIMIZATION_FLAGS and
            (optimization == "size" or (target == "esp32" and libc == "picolibc")),
            "unknown or unsupported qualification optimization profile")
    c = config_values(raw)
    if optimization == "performance":
        require(all(c.get(k) == "y" for k in
                    ("CONFIG_APP_REPRODUCIBLE_BUILD", "CONFIG_COMPILER_HIDE_PATHS_MACROS")) and
                all(c.get(k, "n") == "n" for k in
                    ("CONFIG_APP_COMPILE_TIME_DATE", "CONFIG_BOOTLOADER_COMPILE_TIME_DATE")),
                "performance experiment requires resolved reproducible config")
    selected = OPTIMIZATION_CONFIG[optimization]
    require(all(c.get(k, "n") == "n" for k in
                (*[v for v in OPTIMIZATION_CONFIG.values() if v != selected],
                 "CONFIG_COMPILER_OPTIMIZATION_DEBUG", "CONFIG_COMPILER_OPTIMIZATION_NONE")),
            "mixed optimization selection")
    for key, value in {"CONFIG_IDF_TARGET": f'"{target}"',
                       f"CONFIG_IDF_TARGET_{target.upper()}": "y",
                       "CONFIG_ESPTOOLPY_FLASHSIZE_4MB": "y",
                       selected: "y",
                       f"CONFIG_LIBC_{libc.upper()}": "y", "CONFIG_PARTITION_TABLE_CUSTOM": "y",
                       "CONFIG_PARTITION_TABLE_MD5": "y",
                       "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME": '"../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"'}.items():
        require(c.get(key) == value, f"config mismatch: {key}")
    opposite = "NEWLIB" if libc == "picolibc" else "PICOLIBC"
    require(c.get(f"CONFIG_LIBC_{opposite}", "n") == "n", "mixed libc selection")
    if libc == "newlib":
        require(c.get("CONFIG_LIBC_NEWLIB_NANO_FORMAT", "n") == "n", "Newlib nano formatting not selected")
    for key in ("CONFIG_COMPILER_CXX_EXCEPTIONS", "CONFIG_COMPILER_CXX_RTTI",
                "CONFIG_SPIRAM", "CONFIG_ESP_REV_NEW_CHIP_TEST",
                f"CONFIG_IDF_TARGET_{'ESP32C3' if target == 'esp32' else 'ESP32'}"):
        require(c.get(key, "n") == "n", f"config enabled: {key}")
    require(int(c.get("CONFIG_PARTITION_TABLE_OFFSET", "-1"), 0) == 0xe000, "config partition offset")
    require(int(c.get("CONFIG_ESP_MAIN_TASK_STACK_SIZE", "-1"), 0) == 8192, "config qualification stack")
    rev = int(c.get(f"CONFIG_{target.upper()}_REV_MIN_FULL", "-1"), 0)
    require(rev in PROFILES[target][3], "config minimum revision")
    max_rev = int(c.get("CONFIG_ESP_REV_MAX_FULL", "-1"), 0)
    require(int(c.get("CONFIG_ESP_REV_MIN_FULL", "-1"), 0) == rev and
            max_rev <= 65535 and all(rev <= board <= max_rev for board in PROFILES[target][2]),
            "config generic revision range")
    return rev, max_rev


def expand_sdk_response(argv, cwd, build, roles, hashes, kind):
    """Expand only the pinned SDK's local toolchain flag files, in argv order.

    ESP-IDF 6.1.1 toolchain.cmake inserts @<build>/toolchain/{cxxflags,ldflags}.
    The SDK writes flags as text, not commands. Accept the unambiguous ASCII
    quote/whitespace subset of GCC response-file syntax; reject backslash
    escapes, nesting, arbitrary response paths, duplicate files and shell tokens.
    This is a structural check of trusted build bytes, not execution attestation.
    """
    reason = f"unsupported {kind} command"
    require(argv and not argv[0].startswith("@"), reason)
    expanded = [argv[0]]
    seen = set()
    for arg in argv[1:]:
        if not arg.startswith("@"):
            expanded.append(arg)
            continue
        require(build is not None and hashes is not None and cwd == build, reason)
        matches = [f"toolchain/{role}" for role in roles
                   if arg in ("@" + str(build / "toolchain" / role), "@toolchain/" + role)]
        require(len(matches) == 1 and matches[0] not in seen, reason)
        rel = matches[0]
        seen.add(rel)
        raw = read_local(build, rel, 1024 * 1024, allow_empty=True)
        require(all(b in (9, 10, 13) or 32 <= b <= 126 for b in raw) and b"\\" not in raw,
                "unsupported SDK response-file syntax")
        try:
            flags = shlex.split(raw.decode("ascii"), comments=False, posix=True)
        except ValueError as exc:
            raise Rejected("unsupported SDK response-file quoting") from exc
        require(all(flags), "unsupported SDK response-file syntax")
        digest = sha(raw)
        require(hashes.setdefault(rel, digest) == digest, "SDK response file changed during audit")
        expanded.extend(flags)
    # No second-level compiler/linker response, shell operators or implicit
    # linker/assembler/preprocessor response files hidden in comma arguments.
    require(not any(a in (";", "&&", "||", "|") or
                    any(part.startswith("@") for part in a.split(",")) for a in expanded), reason)
    return expanded


def verify_optimization_marker(argv, optimization):
    """Require the sole explicit research marker; reject aliases, undefines,
    split -D forms and embedded preprocessor arguments mentioning its name.
    The default size rows must not contain the marker at all.
    """
    require(optimization in OPTIMIZATION_FLAGS, "unknown qualification optimization profile")
    markers = [arg for arg in argv if PERFORMANCE_MARKER_NAME in arg]
    require(markers == ([PERFORMANCE_MARKER] if optimization == "performance" else []),
            "optimization compile profile marker")


def verify_compiles(raw, target, source_root, *, build=None, response_hashes=None,
                    libc="picolibc", optimization="size"):
    require(optimization in OPTIMIZATION_FLAGS and
            (optimization == "size" or (target == "esp32" and libc == "picolibc")),
            "unknown or unsupported qualification optimization profile")
    rows = strict_json(raw)
    require(isinstance(rows, list), "compile database shape")
    expected = {(source_root / "firmware/main" / name).resolve() for name in
                ("qualification_core.cpp", "qualification_main.cpp")}
    seen = set()
    compilers = {}
    source_hashes = {}
    prefix = "xtensa-esp32-elf-" if target == "esp32" else "riscv32-esp-elf-"
    for row in rows:
        cwd = Path(row["directory"]).resolve(strict=True)
        src = (cwd / row["file"]).resolve()
        # Audit every first-party firmware C++ TU, not the SDK's vendor flags.
        if not src.is_relative_to(source_root / "firmware"):
            continue
        require(src in expected and src not in seen, "unexpected/duplicate firmware TU")
        argv = row.get("arguments") or shlex.split(row["command"])
        require(isinstance(argv, list) and argv and all(isinstance(a, str) for a in argv), "compile arguments")
        argv = expand_sdk_response(argv, cwd, build, ("cxxflags",), response_hashes, "compile")
        # No command execution, wrappers or inferred toolchain from target label.
        compiler = (cwd / argv[0])
        require(compiler.is_absolute() and Path(argv[0]).is_absolute() and
                compiler.name in (prefix + "g++", prefix + "c++"), "wrong compiler")
        actual = compiler.resolve(strict=True)
        require(actual.is_file(), "compiler not a file")
        standards = [a for a in argv if a.startswith("-std=")]
        require(standards and standards[-1] == "-std=c++20", "effective C++ standard")
        require("-fno-exceptions" in argv and "-fno-rtti" in argv and
                not {"-fexceptions", "-frtti", "-ffast-math", "-Ofast", "-funsafe-math-optimizations"}.intersection(argv) and
                not any(a.startswith("-flto") for a in argv),
                "unsafe C++ flags")
        opts = [a for a in argv if re.fullmatch(r"-O(?:[0-9sgz]|fast)?", a)]
        require(opts and opts[-1] == OPTIMIZATION_FLAGS[optimization], "effective optimization")
        verify_optimization_marker(argv, optimization)
        require(argv.count("-c") == 1 and "-DLUMA_QUALIFICATION_ONLY=1" in argv, "qualification compile marker")
        markers = [a for a in argv if a.startswith("-DLUMA_QUALIFICATION_NEWLIB")]
        require(libc in ("picolibc", "newlib") and
                markers == (["-DLUMA_QUALIFICATION_NEWLIB=1"] if libc == "newlib" else []),
                "libc compile profile marker")
        index = argv.index("-c")
        require(index + 1 < len(argv) and (cwd / argv[index + 1]).resolve() == src,
                "compile source mismatch")
        require(not any(x == "-x" or x.startswith("-x") for x in argv), "explicit language override")
        seen.add(src)
        # Real compiler hash; not a package/toolchain lock. Stream to avoid copying binary.
        if str(actual) not in compilers:
            with actual.open("rb") as stream:
                digest = hashlib.sha256()
                for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                    digest.update(chunk)
                compilers[str(actual)] = digest.hexdigest()
        source_hashes[str(src.relative_to(source_root))] = sha(src.read_bytes())
    require(seen == expected, "missing firmware C++ translation unit")
    require(len(compilers) == 1, "mixed C++ compilers")
    return {"compiler_sha256": compilers, "source_sha256": source_hashes, "translation_units": len(seen)}


def verify_elf(raw, target):
    require(len(raw) >= 52 and raw[:7] == b"\x7fELF\x01\x01\x01", "ELF format")
    kind, machine, version, entry = struct.unpack_from("<HHII", raw, 16)
    require(kind == 2 and machine == PROFILES[target][1] and version == 1 and entry != 0, "ELF target/type/entry")
    phoff, = struct.unpack_from("<I", raw, 28)
    ehsize, phsize, phnum = struct.unpack_from("<HHH", raw, 40)
    require(ehsize == 52 and phsize == 32 and 0 < phnum <= 128 and phoff >= 52 and
            phoff + phsize * phnum <= len(raw), "ELF program headers")
    # At least one file-backed executable load segment contains the entry point.
    executable_entry = False
    for i in range(phnum):
        p_type, offset, vaddr, _, filesz, memsz, flags, _ = struct.unpack_from("<8I", raw, phoff + i * phsize)
        if p_type != 1:
            continue
        require(filesz <= memsz and offset + filesz <= len(raw) and vaddr + memsz <= 1 << 32, "ELF load range")
        executable_entry |= bool(flags & 1 and vaddr <= entry < vaddr + filesz)
    require(executable_entry, "ELF entry not executable")
    return entry


def verify_image(raw, target, revision, max_revision, entry):
    require(24 <= len(raw) <= MAX_IMAGE, "unsigned image size bound")
    require(raw[0] == 0xe9 and 1 <= raw[1] <= 16 and raw[3] >> 4 == 2, "image header")
    require(struct.unpack_from("<I", raw, 4)[0] == entry, "image/ELF entry mismatch")
    chip = struct.unpack_from("<H", raw, 12)[0]
    low, high = struct.unpack_from("<HH", raw, 15)
    require(chip == PROFILES[target][0] and low == revision and high == max_revision and
            low in PROFILES[target][3] and all(low <= board <= high for board in PROFILES[target][2]),
            "image chip/revision")
    require(raw[23] == 1, "image simple hash required")
    checksum = 0xef
    pos = 24
    entry_loaded = False
    for _ in range(raw[1]):
        require(pos + 8 <= len(raw), "image segment header truncated")
        addr, size = struct.unpack_from("<II", raw, pos)
        pos += 8
        require(size % 4 == 0 and pos + size <= len(raw) and addr + size <= 1 << 32, "image segment range")
        entry_loaded |= addr <= entry < addr + size
        for byte in raw[pos:pos + size]:
            checksum ^= byte
        pos += size
    require(entry_loaded, "image entry not loaded")
    end = (pos + 16) // 16 * 16
    require(end + 32 == len(raw), "image unsigned length/trailing data")
    require(raw[pos:end - 1] == bytes(end - 1 - pos) and raw[end - 1] == checksum, "image padding/checksum")
    require(hashlib.sha256(raw[:end]).digest() == raw[end:], "image simple hash mismatch")
    return {"bytes": len(raw), "chip": chip, "min_revision": low, "max_revision": high,
            "unsigned_headroom_bytes": MAX_IMAGE - len(raw)}


def verify_partitions(raw, csv_raw):
    # Only the exact current unsigned candidate format is accepted. MD5 is the
    # IDF format's accidental-corruption check, never a security signature.
    require(len(raw) == 0xc00, "partition binary length")
    require(git_blob(csv_raw) == PARTITION_BLOB, "partition CSV identity")
    expected = []
    for row in csv.reader(line for line in csv_raw.decode("utf-8").splitlines() if line and not line.startswith("#")):
        require(len(row) == 6, "partition CSV shape")
        name, kind, subtype, offset, size, flags = (x.strip() for x in row)
        require(not flags and len(name.encode()) < 16, "partition CSV flags/name")
        expected.append((name, PART_TYPES[kind], SUBTYPES[kind, subtype], int(offset, 0), int(size, 0)))
    require(len(expected) == 7 and len({e[0] for e in expected}) == 7, "partition CSV count")
    pos = 0
    end = 0xf000
    apps = []
    for name, kind, subtype, offset, size in expected:
        magic, typ, sub, off, length, label, flags = struct.unpack_from("<HBBII16sI", raw, pos)
        require((magic, typ, sub, off, length, label, flags) ==
                (0x50aa, kind, subtype, offset, size, name.encode().ljust(16, b"\0"), 0), "partition row mismatch")
        require(offset >= end and size > 0 and offset % (0x10000 if kind == 0 else 0x1000) == 0 and
                size % 0x1000 == 0 and offset + size <= 0x400000, "partition bounds/alignment")
        end = offset + size
        if kind == 0:
            apps.append((name, subtype, size))
        pos += 32
    require(apps == [("ota_0", 0x10, 0x1c0000), ("ota_1", 0x11, 0x1c0000)], "partition OTA slots")
    require(raw[pos:pos + 16] == b"\xeb\xeb" + b"\xff" * 14 and
            raw[pos + 16:pos + 32] == hashlib.md5(raw[:pos], usedforsecurity=False).digest(), "partition MD5")
    require(raw[pos + 32:] == b"\xff" * (len(raw) - pos - 32), "partition trailing data")
    return {"rows": len(expected), "end": end, "slot_bytes": 0x1c0000}


def collect_link_command(build):
    # Query the trusted local build graph; -t commands -s prints the final
    # rule without executing it, compiling, linking, or touching a device.
    ninja = shutil.which("ninja")
    require(ninja is not None, "ninja required for link command evidence")
    result = subprocess.run([ninja, "-C", str(build), "-t", "commands", "-s", PROJECT + ".elf"],
                            capture_output=True, text=True, timeout=30)
    require(result.returncode == 0 and result.stdout.strip(), "ninja link command unavailable")
    return result.stdout.strip()


def linker_paths(argv, option):
    values = []
    for i, item in enumerate(argv):
        if item == option:
            require(i + 1 < len(argv), "incomplete linker option")
            values.append(argv[i + 1])
        elif item.startswith(option) and len(item) > len(option):
            values.append(item[len(option):])
    return values


def verify_map(raw, target, sdk, build, link_command, compile_info, *, response_hashes=None):
    # GCC-generated GNU maps list the input objects, not necessarily -T
    # scripts as LOAD records. Use the final generated Ninja link command
    # together with concrete map assignment evidence. This is NOT an
    # attestation that an adversary could not replace the build outputs.
    lines = raw.decode("utf-8", errors="strict").splitlines()
    require(any(line.startswith("LOAD ") for line in lines), "link map LOAD records missing")
    require("\n" not in link_command, "multiple link commands unsupported")
    argv = shlex.split(link_command)
    if argv[:2] == [":", "&&"] and argv[-2:] == ["&&", ":"]:
        argv = argv[2:-2]
    require(argv and Path(argv[0]).is_absolute() and
            str(Path(argv[0]).resolve(strict=True)) in compile_info["compiler_sha256"], "link compiler mismatch")
    argv = expand_sdk_response(argv, build, build, ("cxxflags", "ldflags"), response_hashes, "link")
    require(argv.count("-o") == 1 and argv.index("-o") + 1 < len(argv) and
            (build / argv[argv.index("-o") + 1]).resolve() == build / (PROJECT + ".elf"), "link output mismatch")
    scripts = linker_paths(argv, "-T")
    directories = [build, *((build / p).resolve() for p in linker_paths(argv, "-L"))]
    if target == "esp32c3":
        script = (sdk / "components/esp_rom/esp32c3/ld/esp32c3.rom.eco7.ld").resolve(strict=True)
        blob = script.read_bytes()
        require(git_blob(blob) == ECO7_BLOB, "ECO7 script identity")
        named = [name for name in scripts if Path(name).name == script.name]
        require(len(named) == 1, "ECO7 link script missing/duplicate")
        # Resolve the same filename in the working directory then ordered
        # explicit -L directories. A shadowing script is never accepted.
        candidates = [p / named[0] for p in directories] if not Path(named[0]).is_absolute() else [Path(named[0])]
        resolved = next((p.resolve() for p in candidates if p.is_file()), None)
        require(resolved == script, "ECO7 link script path")
        # Two exact plain assignments in the pinned ECO7 source; the map
        # must contain the matching values, not just the script name.
        for symbol, value in (("rom1_chip_i2c_readReg", 0x40001924), ("uart_tx_switch", 0x40001c44)):
            pattern = re.compile(r"\s*0x([0-9a-fA-F]+)\s+" + re.escape(symbol) + r"\s*=.*")
            matches = [m for line in lines if (m := pattern.fullmatch(line))]
            require(matches and int(matches[-1].group(1), 16) == value, f"ECO7 map symbol: {symbol}")
        return {"eco7_link_plan": True, "eco7_map_assignments": 2, "eco7_sha256": sha(blob),
                "link_command_sha256": sha(link_command.encode()), "link_execution_attested": False}
    require(not any("esp32c3.rom." in x for x in argv + lines), "wrong target ROM in map/link plan")
    return {"eco7_link_plan": "NA (esp32)", "link_command_sha256": sha(link_command.encode()),
            "link_execution_attested": False}


def verify_placement(raw, target, load):
    """Check generated file placement only; no esptool execution or flash grant."""
    data = strict_json(raw)
    require(data["extra_esptool_args"]["chip"] == target and
            data["flash_settings"]["flash_size"] == "4MB", "flash metadata target/size")
    files = data["flash_files"]
    require(isinstance(files, dict), "flash file map shape")
    offsets = {}
    for key, value in files.items():
        offset = int(key, 0)
        require(offset not in offsets and isinstance(value, str), "flash file map duplicate/type")
        offsets[offset] = value
    boot = 0x1000 if target == "esp32" else 0
    expected = {boot: "bootloader/bootloader.bin", 0xe000: "partition_table/partition-table.bin",
                0x20000: PROJECT + ".bin"}
    # A plain, erased initial OTA data image may be generated by IDF. Its
    # placement is validated separately, and is not permission to write it.
    if 0x15000 in offsets:
        expected[0x15000] = "ota_data_initial.bin"
    require(offsets == expected, "flash file placement")
    boot_raw = load(expected[boot], 0xe000 - boot)
    require(len(boot_raw) >= 24 and boot_raw[0] == 0xe9 and
            struct.unpack_from("<H", boot_raw, 12)[0] == PROFILES[target][0], "bootloader header target")
    if 0x15000 in offsets:
        initial = load(expected[0x15000], 0x2000)
        require(initial == b"\xff" * 0x2000, "initial OTA data not erased")
    return {"bootloader_offset": boot, "bootloader_bytes": len(boot_raw),
            "bootloader_headroom_bytes": 0xe000 - boot - len(boot_raw),
            "partition_offset": 0xe000, "application_offset": 0x20000,
            "bootloader_full_validation": "NOT RUN"}


def audit(build, target, sdk, source_root=ROOT, *, libc="picolibc", optimization="size"):
    build, sdk, source_root = (Path(p).resolve(strict=True) for p in (build, sdk, source_root))
    require(target in PROFILES and build.name == target and build.is_dir(), "target build directory")
    hashes = {}
    def load(rel, size):
        raw = read_local(build, rel, size)
        hashes[rel] = sha(raw)
        return raw
    config = load("sdkconfig", 1024 * 1024)
    revision, max_revision = verify_config(config, target, libc=libc, optimization=optimization)
    compiles = verify_compiles(load("compile_commands.json", 128 * 1024 * 1024), target, source_root,
                               build=build, response_hashes=hashes, libc=libc, optimization=optimization)
    entry = verify_elf(load(PROJECT + ".elf", 64 * 1024 * 1024), target)
    image = verify_image(load(PROJECT + ".bin", MAX_IMAGE), target, revision, max_revision, entry)
    csv_raw = read_local(source_root, "docs/research/DUAL_PARTITIONS_CANDIDATE.csv", 16384)
    partitions = verify_partitions(load("partition_table/partition-table.bin", 4096), csv_raw)
    link_command = collect_link_command(build)
    link = verify_map(load(PROJECT + ".map", 64 * 1024 * 1024), target, sdk, build, link_command, compiles,
                      response_hashes=hashes)
    placement = verify_placement(load("flasher_args.json", 1024 * 1024), target, load)
    return {"schema": 1, "kind": "qualification-output-structural-audit-only", "target": target,
            "resolved_min_revision": revision, "resolved_max_revision": max_revision, "compile": compiles, "image": image,
            "active_product_target": target in ACTIVE_TARGETS,
            **({"libc_profile": "newlib"} if libc == "newlib" else {}),
            **({"optimization_profile": "performance"} if optimization == "performance" else {}),
            "reference_board_revision_coverage": (dict(REFERENCE_BOARD_REVISIONS) if target == "esp32" else {}),
            "reference_board_qualification": "NOT RUN",
            "partitions": partitions, "partition_csv_sha256": sha(csv_raw), "link": link, "placement": placement, "sha256": hashes,
            "signed_padded_size_gate": "NOT RUN", "toolchain_package_lock": "NOT RUN",
            "sdk_and_output_authenticity": "NOT ATTESTED", "ELF_to_BIN_content_equivalence": "NOT ATTESTED", "product_qualification": "NOT RUN", "flash_authorized": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=ACTIVE_TARGETS, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--libc", choices=("picolibc", "newlib"), default="picolibc")
    parser.add_argument("--optimization", choices=tuple(OPTIMIZATION_FLAGS), default="size")
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.build, args.target, args.sdk, libc=args.libc,
                               optimization=args.optimization), indent=2, sort_keys=True))
    except (OSError, ValueError, KeyError, TypeError, AttributeError, struct.error, subprocess.SubprocessError) as exc:
        print(f"qualification output audit rejected: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
