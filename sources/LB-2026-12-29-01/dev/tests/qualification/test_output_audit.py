"""Structural audit test vectors only: never an SDK, target build, or executable image.

No generated fixture is executed. Compiler files are inert bytes, ELF/image
headers are small format vectors, map records are text vectors. The fixture pin and
link-plan read are mocked only to exercise the parser on known bytes; a separate
case checks that the real production pin rejects them. Real local Git and
CMake/Ninja/GNU linker artifacts test the actual command/map grammar. All negatives require
specific rejection reasons, not just an arbitrary exception or nonzero exit.
"""
import copy
import hashlib
import json
import shlex
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
import audit_qualification as a
import build_qualification as runner

ENTRY = 0x40001000
NAMES = ("qualification_main.cpp", "qualification_core.cpp")
# Independent numeric format fixture; do not generate it using production parser.
ROWS = [("nvs", 1, 2, 0xf000, 0x6000), ("otadata", 1, 0, 0x15000, 0x2000),
        ("phy_init", 1, 1, 0x17000, 0x1000), ("nvs_keys", 1, 4, 0x18000, 0x1000),
        ("ota_0", 0, 16, 0x20000, 0x1c0000), ("ota_1", 0, 17, 0x1e0000, 0x1c0000),
        ("luma_data", 1, 0x83, 0x3a0000, 0x50000)]


def partitions(rows=ROWS):
    payload = b"".join(struct.pack("<HBBII16sI", 0x50aa, typ, sub, offset, size, label.encode(), 0)
                       for label, typ, sub, offset, size in rows)
    return (payload + b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(payload, usedforsecurity=False).digest()).ljust(3072, b"\xff")


def image(chip, low, high, *, address=ENTRY, payload=b"\x01\x02\x03\x04"):
    h = bytearray(24)
    h[0:4] = bytes([0xe9, 1, 2, 0x20])
    struct.pack_into("<I", h, 4, ENTRY)
    h[8] = 0xee
    struct.pack_into("<H", h, 12, chip)
    struct.pack_into("<HH", h, 15, low, high)
    h[23] = 1
    out = bytes(h) + struct.pack("<II", address, len(payload)) + payload
    checksum = 0xef
    for b in payload:
        checksum ^= b
    out += b"\0" * (15 - len(out) % 16) + bytes([checksum])
    return out + hashlib.sha256(out).digest()


def elf(machine):
    h = bytearray(84)
    h[:7] = b"\x7fELF\x01\x01\x01"
    struct.pack_into("<HHIIIIIHHHHHH", h, 16, 2, machine, 1, ENTRY, 52, 0, 0, 52, 32, 1, 0, 0, 0)
    struct.pack_into("<8I", h, 52, 1, 84, ENTRY, ENTRY, 4, 4, 5, 4)
    return bytes(h) + b"\x01\x02\x03\x04"


def cfg(target, rev, max_rev):
    return (f'CONFIG_IDF_TARGET="{target}"\nCONFIG_IDF_TARGET_{target.upper()}=y\n'
            'CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y\nCONFIG_COMPILER_OPTIMIZATION_SIZE=y\nCONFIG_LIBC_PICOLIBC=y\n'
            'CONFIG_PARTITION_TABLE_CUSTOM=y\nCONFIG_PARTITION_TABLE_MD5=y\n'
            'CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"\n'
            'CONFIG_PARTITION_TABLE_OFFSET=0xe000\nCONFIG_ESP_MAIN_TASK_STACK_SIZE=8192\n'
            f'CONFIG_{target.upper()}_REV_MIN_FULL={rev}\nCONFIG_ESP_REV_MIN_FULL={rev}\nCONFIG_ESP_REV_MAX_FULL={max_rev}\n').encode()


class Fixture:
    def __init__(self, directory, target):
        self.target = target
        self.root = directory / "source"
        self.build = directory / target
        self.sdk = directory / "inert_sdk_path"
        self.build.mkdir(parents=True)
        self.sdk.mkdir()
        self.core = self.root / "firmware/main"
        self.core.mkdir(parents=True)
        for name in NAMES:
            (self.core / name).write_text("// inert source fixture, not compiled\n")
        p = self.root / "docs/research/DUAL_PARTITIONS_CANDIDATE.csv"
        p.parent.mkdir(parents=True)
        p.write_bytes((ROOT / "docs/research/DUAL_PARTITIONS_CANDIDATE.csv").read_bytes())
        self.csv = p
        self.chip, self.machine, self.rev = (0, 94, 300) if target == "esp32" else (5, 243, 101)
        self.max_rev = 399 if target == "esp32" else 199
        prefix = "xtensa-esp32-elf-" if target == "esp32" else "riscv32-esp-elf-"
        self.compiler = directory / (prefix + "g++")
        self.compiler.write_bytes(b"inert compiler identity fixture, never execute")
        self.rows = [{"directory": str(self.build), "file": str(self.core / name),
                      "arguments": [str(self.compiler), "-std=gnu++26", "-std=c++20", "-Os", "-fno-rtti",
                                    "-fno-exceptions", "-DLUMA_QUALIFICATION_ONLY=1", "-c", str(self.core / name)]}
                     for name in NAMES]
        self.write("compile_commands.json", json.dumps(self.rows).encode())
        self.write("sdkconfig", cfg(target, self.rev, self.max_rev))
        self.write(a.PROJECT + ".elf", elf(self.machine))
        self.write(a.PROJECT + ".bin", image(self.chip, self.rev, self.max_rev))
        self.write("partition_table/partition-table.bin", partitions())
        self.script = self.sdk / "components/esp_rom/esp32c3/ld/esp32c3.rom.eco7.ld"
        self.script.parent.mkdir(parents=True)
        self.script.write_bytes(b"/* inert test script; no ROM symbols */\n")
        self.map = b"LOAD fixture.o\n"
        self.link = shlex.join([str(self.compiler), "-o", a.PROJECT + ".elf"])
        if target == "esp32c3":
            self.link += " " + shlex.join(["-T", self.script.name, "-L", str(self.script.parent)])
            self.map += (b"                0x0000000040001924 rom1_chip_i2c_readReg = 0x40001924\n"
                         b"                0x0000000040001c44 uart_tx_switch = 0x40001c44\n")
        self.write(a.PROJECT + ".map", self.map)
        self.write("bootloader/bootloader.bin", image(self.chip, self.rev, self.max_rev))
        self.write("ota_data_initial.bin", b"\xff" * 8192)
        boot = "0x1000" if target == "esp32" else "0x0"
        self.flash = {"extra_esptool_args": {"chip": target}, "flash_settings": {"flash_size": "4MB"},
                      "flash_files": {boot: "bootloader/bootloader.bin", "0xe000": "partition_table/partition-table.bin",
                                      "0x20000": a.PROJECT + ".bin", "0x15000": "ota_data_initial.bin"}}
        self.write("flasher_args.json", json.dumps(self.flash).encode())

    def write(self, name, data):
        p = self.build / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)

    def audit(self):
        pin = a.git_blob(b"/* inert test script; no ROM symbols */\n")
        with patch.object(a, "ECO7_BLOB", pin), patch.object(a, "collect_link_command", return_value=self.link):
            return a.audit(self.build, self.target, self.sdk, self.root)


class OutputAuditTests(unittest.TestCase):
    def test_two_profiles_and_receipt(self):
        for target in a.PROFILES:
            with self.subTest(target=target), tempfile.TemporaryDirectory() as d:
                f = Fixture(Path(d), target)
                r = f.audit()
                self.assertEqual(r, f.audit())
                self.assertEqual(r["compile"]["translation_units"], 2)
                self.assertEqual(r["image"]["chip"], f.chip)
                self.assertEqual(r["partitions"]["slot_bytes"], 0x1c0000)
                self.assertEqual(r["placement"]["bootloader_offset"], 0x1000 if target == "esp32" else 0)
                self.assertFalse(r["flash_authorized"])
                self.assertEqual(r["active_product_target"], target == "esp32")
                self.assertEqual(r["reference_board_revision_coverage"],
                                 {"LUMA-DEV-01": 301, "LUMA-DEV-02": 300} if target == "esp32" else {})
                self.assertEqual(r["reference_board_qualification"], "NOT RUN")
                self.assertEqual(r["signed_padded_size_gate"], "NOT RUN")
                self.assertEqual(r["product_qualification"], "NOT RUN")
                self.assertEqual(r["sha256"][a.PROJECT + ".bin"], hashlib.sha256((f.build / (a.PROJECT + ".bin")).read_bytes()).hexdigest())
                self.assertFalse((f.build / "qualification_audit.json").exists())

    def test_config_faults(self):
        base = cfg("esp32c3", 101, 199)
        cases = [(b'"esp32c3"', b'"esp32"', "config mismatch: CONFIG_IDF_TARGET"),
                 (b"CONFIG_LIBC_PICOLIBC=y", b"CONFIG_LIBC_PICOLIBC=n", "config mismatch: CONFIG_LIBC_PICOLIBC"),
                 (b"CONFIG_PARTITION_TABLE_MD5=y", b"CONFIG_PARTITION_TABLE_MD5=n", "config mismatch: CONFIG_PARTITION_TABLE_MD5"),
                 (b"0xe000", b"0x8000", "config partition offset"),
                 (b"8192", b"4096", "config qualification stack"),
                 (b"CONFIG_ESP32C3_REV_MIN_FULL=101", b"CONFIG_ESP32C3_REV_MIN_FULL=100", "config minimum revision"),
                 (b"CONFIG_ESP_REV_MIN_FULL=101", b"CONFIG_ESP_REV_MIN_FULL=100", "config generic revision range"),
                 (b"CONFIG_ESP_REV_MAX_FULL=199", b"CONFIG_ESP_REV_MAX_FULL=100", "config generic revision range")]
        for old, new, reason in cases:
            with self.subTest(reason=reason, old=old), self.assertRaisesRegex(a.Rejected, reason):
                a.verify_config(base.replace(old, new), "esp32c3")
        for key in (b"CONFIG_COMPILER_CXX_EXCEPTIONS", b"CONFIG_COMPILER_CXX_RTTI", b"CONFIG_SPIRAM", b"CONFIG_IDF_TARGET_ESP32"):
            with self.subTest(key=key), self.assertRaisesRegex(a.Rejected, "config enabled"):
                a.verify_config(base + key + b"=y\n", "esp32c3")
        with self.assertRaisesRegex(a.Rejected, "duplicate config"):
            a.verify_config(base + b"CONFIG_ESP_REV_MAX_FULL=199\n", "esp32c3")

    def test_esp32_configuration_revisions(self):
        for low, high in ((300, 301), (300, 399), (300, 65535)):
            self.assertEqual(a.verify_config(cfg("esp32", low, high), "esp32"), (low, high))
        for low, high in ((299, 399), (301, 399), (302, 399)):
            with self.subTest(low=low, high=high), self.assertRaisesRegex(a.Rejected, "config minimum revision"):
                a.verify_config(cfg("esp32", low, high), "esp32")
        for low, high in ((300, 299), (300, 300), (300, 65536)):
            with self.subTest(low=low, high=high), self.assertRaisesRegex(a.Rejected, "config generic revision range"):
                a.verify_config(cfg("esp32", low, high), "esp32")

    def test_esp32_image_revisions(self):
        for low, high in ((300, 301), (300, 399), (300, 65535)):
            report = a.verify_image(image(0, low, high), "esp32", low, high, ENTRY)
            self.assertEqual((report["min_revision"], report["max_revision"]), (low, high))
        for low, high in ((299, 399), (301, 399), (300, 300), (300, 299)):
            with self.subTest(low=low, high=high), self.assertRaisesRegex(a.Rejected, "image chip/revision"):
                a.verify_image(image(0, low, high), "esp32", low, high, ENTRY)
        for chip, low, high in ((5, 300, 399), (0, 300, 301)):
            with self.subTest(chip=chip, high=high), self.assertRaisesRegex(a.Rejected, "image chip/revision"):
                a.verify_image(image(chip, low, high), "esp32", 300, 399, ENTRY)

    def test_active_cli_scope(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            run = subprocess.run([sys.executable, str(ROOT / "tools/audit_qualification.py"),
                                  "--target", "esp32c3", "--build", str(root / "absent"),
                                  "--sdk", str(root / "absent-sdk")], capture_output=True, text=True, timeout=10)
            self.assertEqual(run.returncode, 2)
            self.assertIn("invalid choice", run.stderr)
            self.assertEqual(run.stdout, "")
            self.assertFalse((root / "absent").exists())

    def test_compile_faults(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d), "esp32")
            cases = [("-std=gnu++26", "effective C\\+\\+ standard"), ("-O2", "effective optimization"),
                     ("-fexceptions", "unsafe C\\+\\+ flags"), ("-frtti", "unsafe C\\+\\+ flags"),
                     ("-ffast-math", "unsafe C\\+\\+ flags"), ("-flto", "unsafe C\\+\\+ flags"), ("@args.rsp", "unsupported compile command")]
            for flag, reason in cases:
                rows = copy.deepcopy(f.rows)
                rows[0]["arguments"].append(flag)
                with self.subTest(flag=flag), self.assertRaisesRegex(a.Rejected, reason):
                    a.verify_compiles(json.dumps(rows), f.target, f.root)
            for remove, reason in [("-fno-rtti", "unsafe C\\+\\+ flags"), ("-DLUMA_QUALIFICATION_ONLY=1", "qualification compile marker")]:
                rows = copy.deepcopy(f.rows); rows[0]["arguments"].remove(remove)
                with self.subTest(remove=remove), self.assertRaisesRegex(a.Rejected, reason):
                    a.verify_compiles(json.dumps(rows), f.target, f.root)
            with self.assertRaisesRegex(a.Rejected, "missing firmware C\\+\\+ translation unit"):
                a.verify_compiles(json.dumps(f.rows[:1]), f.target, f.root)
            with self.assertRaisesRegex(a.Rejected, "duplicate firmware TU"):
                a.verify_compiles(json.dumps(f.rows + f.rows[:1]), f.target, f.root)
            rows = copy.deepcopy(f.rows); rows[0]["arguments"][0] = "/usr/bin/g++"
            with self.assertRaisesRegex(a.Rejected, "wrong compiler"):
                a.verify_compiles(json.dumps(rows), f.target, f.root)
            rows = copy.deepcopy(f.rows); rows[0]["file"] = str(f.core / "unexpected.c")
            with self.assertRaisesRegex(a.Rejected, "unexpected/duplicate firmware TU"):
                a.verify_compiles(json.dumps(rows), f.target, f.root)

    def test_compile_and_metadata_extra_negatives(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d), "esp32")
            rows = copy.deepcopy(f.rows)
            rows[0]["arguments"][-1] = str(f.core / NAMES[1])
            with self.assertRaisesRegex(a.Rejected, "compile source mismatch"):
                a.verify_compiles(json.dumps(rows), f.target, f.root)
            rows = copy.deepcopy(f.rows)
            rows[0]["arguments"].append("-xc")
            with self.assertRaisesRegex(a.Rejected, "explicit language override"):
                a.verify_compiles(json.dumps(rows), f.target, f.root)
            with self.assertRaisesRegex(a.Rejected, "duplicate JSON key"):
                a.strict_json('{"flash_files":{},"flash_files":{}}')
            f.write("flasher_args.json", json.dumps(f.flash).replace('"0x1000":', '"4096":"other.bin","0x1000":').encode())
            with self.assertRaisesRegex(a.Rejected, "flash file map duplicate/type"):
                f.audit()

    def test_sdk_response_file_expansion(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d).resolve(), "esp32")
            # Exact path roles from pinned v6.1.1 toolchain.cmake, inert flags.
            cxx = b'-std=gnu++26\n-fno-exceptions\n-DLABEL="two words"\n'
            ld = b'-Wl,--gc-sections\n'
            f.write("toolchain/cxxflags", cxx)
            f.write("toolchain/ldflags", ld)
            cxx_arg = "@" + str(f.build / "toolchain/cxxflags")
            ld_arg = "@" + str(f.build / "toolchain/ldflags")
            for row in f.rows:
                row["arguments"].insert(1, cxx_arg)
            f.write("compile_commands.json", json.dumps(f.rows).encode())
            f.link = shlex.join([str(f.compiler), cxx_arg, ld_arg, "-o", a.PROJECT + ".elf"])
            r = f.audit()
            self.assertEqual(r["compile"]["translation_units"], 2)
            self.assertEqual(r["sha256"]["toolchain/cxxflags"], hashlib.sha256(cxx).hexdigest())
            self.assertEqual(r["sha256"]["toolchain/ldflags"], hashlib.sha256(ld).hexdigest())
            self.assertFalse(r["flash_authorized"])
            # New raw bytes must not be silently substituted across observations.
            with self.assertRaisesRegex(a.Rejected, "SDK response file changed during audit"):
                a.verify_compiles(json.dumps(f.rows), f.target, f.root, build=f.build,
                                  response_hashes={"toolchain/cxxflags": "different hash"})
            f.write("toolchain/ldflags", b'-Wl,-T,esp32c3.rom.test.ld\n')
            with self.assertRaisesRegex(a.Rejected, "wrong target ROM in map/link plan"):
                f.audit()

    def test_sdk_response_rejects_unknown_nested_and_ambiguous(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d).resolve(), "esp32")
            rel = "toolchain/cxxflags"
            arg = "@" + str(f.build / rel)
            f.write(rel, b'-Os\n')
            for flags, reason in [(["@args.rsp"], "unsupported compile command"),
                                  (["@toolchain/ldflags"], "unsupported compile command"),
                                  (["@toolchain/../toolchain/cxxflags"], "unsupported compile command"),
                                  ([arg, arg], "unsupported compile command"),
                                  (["-Wl,@args.rsp"], "unsupported compile command")]:
                rows = copy.deepcopy(f.rows)
                rows[0]["arguments"][1:1] = flags
                with self.subTest(flags=flags), self.assertRaisesRegex(a.Rejected, reason):
                    a.verify_compiles(json.dumps(rows), f.target, f.root, build=f.build, response_hashes={})
            rows = copy.deepcopy(f.rows)
            rows[0]["arguments"].insert(1, arg)
            for raw, reason in [(b'@other.rsp\n', "unsupported compile command"),
                                (b'&&\n', "unsupported compile command"),
                                (b'-Wl,@other.rsp\n', "unsupported compile command"),
                                (b'\\-Os\n', "unsupported SDK response-file syntax"),
                                (b'-Os\x00\n', "unsupported SDK response-file syntax"),
                                (b'"unterminated\n', "unsupported SDK response-file quoting")]:
                f.write(rel, raw)
                with self.subTest(raw=raw), self.assertRaisesRegex(a.Rejected, reason):
                    a.verify_compiles(json.dumps(rows), f.target, f.root, build=f.build, response_hashes={})
            f.write(rel, b'')  # SDK explicitly creates empty flag files too.
            self.assertEqual(a.verify_compiles(json.dumps(rows), f.target, f.root, build=f.build,
                                               response_hashes={"toolchain/cxxflags": hashlib.sha256(b'').hexdigest()})
                             ["translation_units"], 2)

    def test_sdk_response_preserves_effective_flags(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d).resolve(), "esp32")
            rel = "toolchain/cxxflags"
            rows = copy.deepcopy(f.rows)
            # A late response must not hide a standard/optimization override.
            rows[0]["arguments"].append("@" + str(f.build / rel))
            for raw, reason in [(b'-std=gnu++26\n', "effective C\\+\\+ standard"),
                                (b'-O2\n', "effective optimization"),
                                (b'-fexceptions\n', "unsafe C\\+\\+ flags"),
                                (b'-frtti\n', "unsafe C\\+\\+ flags"),
                                (b'-flto\n', "unsafe C\\+\\+ flags"),
                                (b'-xc\n', "explicit language override")]:
                f.write(rel, raw)
                with self.subTest(raw=raw), self.assertRaisesRegex(a.Rejected, reason):
                    a.verify_compiles(json.dumps(rows), f.target, f.root, build=f.build, response_hashes={})

    def test_actual_git_checkout(self):
        with tempfile.TemporaryDirectory() as d:
            repo = Path(d).resolve()
            def git(*args):
                return subprocess.check_output(["git", "-C", str(repo), *args], text=True, stderr=subprocess.STDOUT).strip()
            git("init", "-q")
            git("config", "user.name", "Luma qualification fixture")
            git("config", "user.email", "fixture@example.invalid")
            source = repo / "source.cpp"; source.write_text("int main() {}\n")
            git("add", "source.cpp"); git("commit", "-qm", "initial local fixture")
            head = git("rev-parse", "HEAD")
            self.assertEqual(runner.verify_checkout(repo, head)["tree"], git("rev-parse", "HEAD^{tree}"))
            with self.assertRaisesRegex(a.Rejected, "expected full Git commit SHA"):
                runner.verify_checkout(repo, head[:12])
            with self.assertRaisesRegex(a.Rejected, "checkout commit mismatch"):
                runner.verify_checkout(repo, "0" * 40)
            source.write_text("dirty\n")
            with self.assertRaisesRegex(a.Rejected, "checkout working tree is not clean"):
                runner.verify_checkout(repo, head)
            git("restore", "source.cpp")
            git("update-index", "--assume-unchanged", "source.cpp")
            with self.assertRaisesRegex(a.Rejected, "checkout incomplete or masked paths"):
                runner.verify_checkout(repo, head)
            git("update-index", "--no-assume-unchanged", "source.cpp")
            git("update-index", "--skip-worktree", "source.cpp")
            with self.assertRaisesRegex(a.Rejected, "checkout incomplete or masked paths"):
                runner.verify_checkout(repo, head)
            git("update-index", "--no-skip-worktree", "source.cpp")
            sub = repo / "nested"; sub.mkdir()
            with self.assertRaisesRegex(a.Rejected, "not the requested checkout root"):
                runner.verify_checkout(sub, head)
            source.write_text("int main() {return 1;}\n")
            git("add", "source.cpp"); git("commit", "-qm", "concurrent revision")
            with self.assertRaisesRegex(a.Rejected, "checkout commit mismatch"):
                runner.verify_checkout(repo, head)

    def test_receipt_no_overwrite_or_failed_pass(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d), "esp32")
            source_id = {"commit": "fixture-source-not-a-commit"}
            sdk_id = {"commit": "fixture-sdk-not-a-commit"}
            receipt = f.build / "qualification_audit.json"
            app = a.PROJECT + ".bin"
            original = (f.build / app).read_bytes()
            f.write(app, original[:-1])
            with self.assertRaisesRegex(a.Rejected, "image unsigned length/trailing data"):
                runner.record_output_audit(f.build, f.target, f.sdk, source_id, sdk_id, source_root=f.root)
            self.assertFalse(receipt.exists())
            f.write(app, original)
            with patch.object(a, "collect_link_command", return_value=f.link):
                report = runner.record_output_audit(f.build, f.target, f.sdk, source_id, sdk_id, source_root=f.root)
            self.assertEqual(report, json.loads(receipt.read_text()))
            raw = receipt.read_bytes()
            with self.assertRaises(FileExistsError), patch.object(a, "collect_link_command", return_value=f.link):
                runner.record_output_audit(f.build, f.target, f.sdk, source_id, sdk_id, source_root=f.root)
            self.assertEqual(raw, receipt.read_bytes())

    def test_elf_faults(self):
        raw = elf(243)
        for offset, replacement, reason in [(18, struct.pack("<H", 94), "ELF target/type/entry"),
                                            (4, b"\x02", "ELF format"), (44, b"\x00\x00", "ELF program headers"),
                                            (68, struct.pack("<I", 1000), "ELF load range"),
                                            (76, struct.pack("<I", 4), "ELF entry not executable")]:
            with self.subTest(offset=offset), self.assertRaisesRegex(a.Rejected, reason):
                a.verify_elf(raw[:offset] + replacement + raw[offset+len(replacement):], "esp32c3")

    def test_image_faults(self):
        base = image(5, 101, 199)
        cases = [(image(0, 101, 199), "image chip/revision"), (image(5, 100, 199), "image chip/revision"),
                 (image(5, 101, 100), "image chip/revision"), (image(5, 101, 200), "image chip/revision"),
                 (image(5, 101, 199, address=ENTRY+4), "image entry not loaded"),
                 (base[:3] + b"\x30" + base[4:], "image header"),
                 (base[:23] + b"\x00" + base[24:], "image simple hash required"),
                 (base[:28] + b"\xff" * 4 + base[32:], "image segment range"),
                 (base[:-33] + bytes([base[-33] ^ 1]) + base[-32:], "image padding/checksum"),
                 (base[:-1] + bytes([base[-1] ^ 1]), "image simple hash mismatch"),
                 (base + b"x", "image unsigned length/trailing data"), (base[:25], "image segment header truncated"),
                 (base.ljust(a.MAX_IMAGE + 1, b"\0"), "unsigned image size bound")]
        for raw, reason in cases:
            with self.subTest(reason=reason), self.assertRaisesRegex(a.Rejected, reason):
                a.verify_image(raw, "esp32c3", 101, 199, ENTRY)
        with self.assertRaisesRegex(a.Rejected, "image/ELF entry mismatch"):
            a.verify_image(base, "esp32c3", 101, 199, ENTRY+4)

    def test_partition_faults(self):
        base = partitions()
        csv_bytes = (ROOT / "docs/research/DUAL_PARTITIONS_CANDIDATE.csv").read_bytes()
        altered = list(ROWS); altered[4] = ("ota_0", 0, 16, 0x20000, 0x1b0000)
        for raw, reason in [(partitions(altered), "partition row mismatch"), (base[:0x800], "partition binary length"),
                            (base[:240] + bytes([base[240] ^ 1]) + base[241:], "partition MD5"),
                            (base[:-1]+b"\0", "partition trailing data")]:
            with self.subTest(reason=reason), self.assertRaisesRegex(a.Rejected, reason):
                a.verify_partitions(raw, csv_bytes)
        with self.assertRaisesRegex(a.Rejected, "partition CSV identity"):
            a.verify_partitions(base, csv_bytes + b"# changed\n")

    def test_map_and_placement_faults(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d), "esp32c3")
            with self.assertRaisesRegex(a.Rejected, "ECO7 script identity"):
                a.verify_map(f.map, f.target, f.sdk, f.build, f.link, a.verify_compiles(json.dumps(f.rows), f.target, f.root))  # real pin, not patched
            f.write(a.PROJECT + ".map", b"LOAD other.o\n# " + str(f.script).encode())
            with self.assertRaisesRegex(a.Rejected, "ECO7 map symbol"):
                f.audit()
            f.write(a.PROJECT + ".map", f.map)
            link = f.link; f.link = f.link.split(" -T ")[0]
            with self.assertRaisesRegex(a.Rejected, "ECO7 link script missing/duplicate"):
                f.audit()
            f.link = link
            shadow = f.build / f.script.name; shadow.write_text("shadow")
            with self.assertRaisesRegex(a.Rejected, "ECO7 link script path"):
                f.audit()
            shadow.unlink()
            f.write(a.PROJECT + ".map", f.map.replace(b"0x0000000040001924", b"0x0000000040001928"))
            with self.assertRaisesRegex(a.Rejected, "ECO7 map symbol"):
                f.audit()
            f.write(a.PROJECT + ".map", f.map)
            cases = [("0x0", "0x1000", "flash file placement"), ("0x20000", "0x1e0000", "flash file placement")]
            for old, new, reason in cases:
                metadata = copy.deepcopy(f.flash); metadata["flash_files"][new] = metadata["flash_files"].pop(old)
                f.write("flasher_args.json", json.dumps(metadata).encode())
                with self.subTest(old=old), self.assertRaisesRegex(a.Rejected, reason):
                    f.audit()
            f.write("flasher_args.json", json.dumps(f.flash).encode())
            f.write("bootloader/bootloader.bin", b"\0" * 0xe001)
            with self.assertRaisesRegex(a.Rejected, "artifact size: bootloader"):
                f.audit()
            f.write("bootloader/bootloader.bin", image(0, 300, 399))
            with self.assertRaisesRegex(a.Rejected, "bootloader header target"):
                f.audit()
            f.write("bootloader/bootloader.bin", image(5, 101, 199))
            f.write("ota_data_initial.bin", b"\0" * 8192)
            with self.assertRaisesRegex(a.Rejected, "initial OTA data not erased"):
                f.audit()

    def test_real_host_ninja_link_shape(self):
        # Use actual CMake/Ninja/GNU linker artifacts to test the map/command
        # grammar; the host executable is NOT run or treated as target code.
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d), "esp32c3")
            host = Path(d) / "host-build"
            f.script.write_text("rom1_chip_i2c_readReg = 0x40001924;\nuart_tx_switch = 0x40001c44;\n"
                                "SECTIONS { .luma_fixture : { BYTE(0) } } INSERT AFTER .text;\n")
            (f.core / NAMES[0]).write_text("int main() {return 0;}\n")
            (f.core / NAMES[1]).write_text("int unused_fixture() {return 1;}\n")
            (f.root / "CMakeLists.txt").write_text(
                'cmake_minimum_required(VERSION 3.22)\nproject(host_fixture LANGUAGES CXX)\n'
                'set(CMAKE_EXPORT_COMPILE_COMMANDS ON)\n'
                f'add_executable({a.PROJECT}.elf firmware/main/{NAMES[0]} firmware/main/{NAMES[1]})\n'
                f'target_link_options({a.PROJECT}.elf PRIVATE "-T" "{f.script}" "-Wl,-Map={host / (a.PROJECT + ".map")}")\n')
            subprocess.run(["cmake", "-S", str(f.root), "-B", str(host), "-G", "Ninja", "-DCMAKE_CXX_COMPILER=g++"],
                           check=True, capture_output=True, timeout=30)
            subprocess.run(["cmake", "--build", str(host)], check=True, capture_output=True, timeout=30)
            link = a.collect_link_command(host)
            rows = json.loads((host / "compile_commands.json").read_bytes())
            first = shlex.split(rows[0]["command"])[0]
            compile_info = {"compiler_sha256": {str(Path(first).resolve()): "host fixture only"}}
            raw_map = (host / (a.PROJECT + ".map")).read_bytes()
            self.assertFalse(any(line.startswith(b"LOAD ") and f.script.name.encode() in line for line in raw_map.splitlines()))
            with patch.object(a, "ECO7_BLOB", a.git_blob(f.script.read_bytes())):
                evidence = a.verify_map(raw_map, f.target, f.sdk, host, link, compile_info)
            self.assertEqual(evidence["eco7_map_assignments"], 2)
            self.assertFalse(evidence["link_execution_attested"])
            with self.assertRaisesRegex(a.Rejected, "ELF format|ELF target/type/entry"):
                a.verify_elf((host / (a.PROJECT + ".elf")).read_bytes(), f.target)
            with self.assertRaisesRegex(a.Rejected, "wrong compiler"):
                a.verify_compiles((host / "compile_commands.json").read_bytes(), f.target, f.root)

    def test_missing_and_escape_cli(self):
        with tempfile.TemporaryDirectory() as d:
            f = Fixture(Path(d), "esp32")
            outside = Path(d) / "outside.bin"; outside.write_bytes(b"outside")
            p = f.build / (a.PROJECT + ".bin"); p.unlink(); p.symlink_to(outside)
            with self.assertRaisesRegex(a.Rejected, "artifact path"):
                f.audit()
            p.unlink()
            with self.assertRaises(FileNotFoundError):
                f.audit()
            # CLI's failure behavior, no fake SDK invocation. It fails on an
            # empty genuine target directory before reading any output.
            empty = Path(d) / "empty" / "esp32"; empty.mkdir(parents=True)
            run = subprocess.run([sys.executable, str(ROOT / "tools/audit_qualification.py"),
                                  "--target", "esp32", "--build", str(empty), "--sdk", str(f.sdk)],
                                 capture_output=True, text=True, timeout=10)
            self.assertEqual(run.returncode, 1)
            self.assertIn("qualification output audit rejected:", run.stderr)
            self.assertEqual(run.stdout, "")


if __name__ == "__main__":
    unittest.main(verbosity=2)
