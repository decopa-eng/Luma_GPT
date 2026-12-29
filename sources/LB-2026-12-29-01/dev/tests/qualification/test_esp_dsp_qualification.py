"""Inert/static fixtures for the separate DSP candidate; no ESP-DSP or SDK is run."""
import json
from pathlib import Path
import re
import sys
import tempfile
from types import SimpleNamespace as NS
import unittest

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import qualify_esp_dsp as q


def config():
    return b'''CONFIG_IDF_TARGET="esp32"
CONFIG_IDF_TARGET_ESP32=y
CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
CONFIG_COMPILER_OPTIMIZATION_SIZE=y
CONFIG_LIBC_PICOLIBC=y
CONFIG_DSP_OPTIMIZED=y
CONFIG_DSP_MAX_FFT_SIZE_512=y
CONFIG_DSP_MAX_FFT_SIZE=512
CONFIG_PARTITION_TABLE_CUSTOM=y
CONFIG_PARTITION_TABLE_MD5=y
CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="../../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"
CONFIG_PARTITION_TABLE_OFFSET=0xE000
CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192
CONFIG_ESP32_REV_MIN_FULL=300
CONFIG_ESP_REV_MIN_FULL=300
CONFIG_ESP_REV_MAX_FULL=399
'''


class DspFixtures(unittest.TestCase):
    def test_static_isolation_and_call_free_source(self):
        cmake = (ROOT / q.PROJECT_PATH / "CMakeLists.txt").read_text()
        main = (ROOT / q.PROJECT_PATH / "main/CMakeLists.txt").read_text()
        source = (ROOT / q.MAIN_SOURCE).read_text()
        defaults = (ROOT / q.PROJECT_PATH / "sdkconfig.defaults").read_text()
        self.assertIn('LUMA_BUILD_MODE STREQUAL "esp-dsp-qualification"', cmake)
        self.assertIn('"$ENV{IDF_COMPONENT_MANAGER}" STREQUAL "0"', cmake)
        self.assertIn('set(EXTRA_COMPONENT_DIRS "${LUMA_ESP_DSP_SOURCE}")', cmake)
        self.assertNotIn("FetchContent", cmake)
        self.assertNotIn("ExternalProject", cmake)
        self.assertIn('SRCS "dsp_qualification.cpp"', main)
        self.assertIn("PRIV_REQUIRES esp-dsp", main)
        self.assertIn("-std=c++20 -fno-exceptions -fno-rtti", main)
        self.assertIn("CONFIG_DSP_MAX_FFT_SIZE_512=y", defaults)
        self.assertIn("CONFIG_DSP_OPTIMIZED=y", defaults)
        for symbol in q.LINK_SYMBOLS:
            self.assertEqual(source.count("decltype(&" + symbol + ")"), 1)
            self.assertEqual(source.count("= &" + symbol + ";"), 1)
            self.assertIsNone(re.search(r"\b" + re.escape(symbol) + r"\s*\(", source))
        self.assertIn("sizeof(Workspace512) == 3072", source)
        self.assertNotIn("Workspace512 workspace", source)
        self.assertNotIn("gpio_", source)

    def test_config_profile(self):
        self.assertEqual(q.check_config(config()), (300, 399))

    def test_config_rejects_alternates_duplicates_and_unsafe_flags(self):
        for changed in (
            config().replace(b"CONFIG_DSP_MAX_FFT_SIZE=512", b"CONFIG_DSP_MAX_FFT_SIZE=1024"),
            config().replace(b"CONFIG_DSP_OPTIMIZED=y", b"CONFIG_DSP_OPTIMIZED=n"),
            config().replace(b"CONFIG_LIBC_PICOLIBC=y", b"CONFIG_LIBC_PICOLIBC=n"),
            config().replace(b"CONFIG_ESP_REV_MAX_FULL=399", b"CONFIG_ESP_REV_MAX_FULL=300"),
            config() + b"CONFIG_COMPILER_CXX_RTTI=y\n",
            config() + b"CONFIG_DSP_MAX_FFT_SIZE=512\n",
            config().replace(b"../../docs/research/", b"../docs/research/"),
        ):
            with self.subTest(changed=changed[-80:]), self.assertRaises(q.Rejected):
                q.check_config(changed)

    def test_paths_fresh_separate(self):
        with tempfile.TemporaryDirectory() as tmp:
            parent = Path(tmp).resolve()
            root, sdk, dsp, output = [parent / x for x in ("luma", "sdk", "esp-dsp", "esp32")]
            for p in (root, sdk, dsp):
                p.mkdir()
            q.check_paths(root, sdk, dsp, output)
            for bad in (root / "esp32", sdk / "esp32", dsp / "esp32", parent / "esp32c3"):
                with self.assertRaises(q.Rejected):
                    q.check_paths(root, sdk, dsp, bad)
            output.mkdir()
            with self.assertRaises(q.Rejected):
                q.check_paths(root, sdk, dsp, output)

    def test_map_owned_range_and_zero_size_assembly(self):
        symbol = NS(name="dsps_fft2r_sc16_ae32_", value=0x1004, size=0)
        archive = "esp-idf/esp-dsp/libesp-dsp.a"
        member = "dsps_fft2r_sc16_ae32.S.obj"
        text = f"Discarded input sections\n .text 0x1004 0x50 other.a(x.o)\nLinker script and memory map\n .text 0x1000 0x50 {archive}({member})\nCross Reference Table\n"
        row = q.map_member(text, symbol, archive, member, Path("/tmp/esp32"))
        self.assertEqual(row["symbol_bytes"], 0)
        self.assertEqual(row["map_input_bytes"], 0x50)
        multiline = text.replace(" .text 0x1000", " .text\n    0x1000")
        self.assertEqual(q.map_member(multiline, symbol, archive, member, Path("/tmp/esp32")), row)
        for change in (text.replace(member, "fake.S.obj"), text.replace("0x1000 0x50", "0x1000 0x0"),
                       text.replace("0x1000 0x50", "0x2000 0x50"),
                       text.replace("Linker script and memory map", "Discarded input sections"),
                       text.replace("Cross Reference Table", f" .text 0x1000 0x50 {archive}({member})\nCross Reference Table")):
            with self.assertRaises(q.Rejected):
                q.map_member(change, symbol, archive, member, Path("/tmp/esp32"))

    def test_linked_function_requires_executable_range(self):
        sym = NS(name="dsps_fft2r_sc16_ae32_", value=0x1004, size=0, binding=1, kind=2, section=1)
        section = NS(kind=1, flags=6, addr=0x1000, offset=0x300, size=0x40)
        elf = NS(symbols=[sym], sections=[None, section], loads=[(0x300, 0x1000, 0x40)])
        self.assertIs(q.linked_function(elf, sym.name), sym)
        sym.name = "dsps_fft2r_sc16_ansi_"
        with self.assertRaises(q.Rejected):
            q.linked_function(elf, sym.name)
        sym.size = 16
        self.assertIs(q.linked_function(elf, sym.name), sym)
        elf.loads = [(0x400, 0x1000, 0x40)]
        with self.assertRaises(q.Rejected):
            q.linked_function(elf, sym.name)

    def test_pointer_sections_require_all_names(self):
        symbols = [NS(name="", binding=0, section=0), NS(name="", binding=0, section=2)]
        symbols += [NS(name=s, binding=1, section=0) for s in q.LINK_SYMBOLS]
        sections = [NS(name=""), NS(name=".text.app_main"), NS(name=".literal.app_main")]
        relocations = [NS(kind=11, section=1, symbol=1, offset=23)]
        relocations += [NS(kind=1, section=2, symbol=i, offset=4*i) for i in range(2, len(symbols))]
        obj = NS(symbols=symbols, sections=sections, relocations=relocations)
        self.assertEqual(set(q.pointer_witness(obj, NS(section=1))), set(q.LINK_SYMBOLS))
        obj.relocations = relocations[1:]
        with self.assertRaises(q.Rejected):
            q.pointer_witness(obj, NS(section=1))
        obj.relocations = relocations[:-1]
        with self.assertRaises(q.Rejected):
            q.pointer_witness(obj, NS(section=1))

    def test_compile_db_selected_vendor_and_first_party_rows(self):
        with tempfile.TemporaryDirectory() as tmp:
            parent = Path(tmp).resolve()
            root, sdk, dsp, build, compiler = [parent / x for x in ("luma", "sdk", "esp-dsp", "esp32", "tools")]
            for p in (root, sdk, dsp, build, compiler):
                p.mkdir()
            for ext in ("gcc", "g++"):
                (compiler / ("xtensa-esp32-elf-" + ext)).write_bytes(b"inert compiler fixture")
            rows = []
            for source, owner, ext in [(root/q.MAIN_SOURCE,"main","g++"), (dsp/q.ANSI,"esp-dsp","gcc"),
                                       (dsp/q.AE32,"esp-dsp","gcc"), (dsp/q.COMMON,"esp-dsp","g++")]:
                source.parent.mkdir(parents=True, exist_ok=True)
                source.write_bytes(b"inert source")
                obj = build / f"esp-idf/{owner}/CMakeFiles/__idf_{owner}.dir" / (source.name + ".obj")
                obj.parent.mkdir(parents=True, exist_ok=True)
                obj.write_bytes(b"inert object")
                flags = ["-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti", "-DLUMA_DSP_LINK_QUALIFICATION_ONLY=1"] if owner == "main" else []
                rows.append({"directory": str(build), "file": str(source), "arguments": [str(compiler / ("xtensa-esp32-elf-" + ext)), *flags, "-o", str(obj), "-c", str(source)]})
            def audit(items):
                return q.inspect_compile_db(json.dumps(items).encode(), root, sdk, dsp, build)
            result = audit(rows)
            self.assertEqual(result["first_party_translation_units"], 1)
            self.assertEqual(result["vendor_compile_db_rows"], 3)
            self.assertEqual(set(result["selected_rows"]), {q.MAIN_SOURCE, q.ANSI, q.AE32, q.COMMON})
            for invalid in (rows[:-1], rows + rows[:1]):
                with self.assertRaises(q.Rejected):
                    audit(invalid)
            rows[0]["arguments"].insert(2, "-std=c++23")
            with self.assertRaises(q.Rejected):
                audit(rows)


if __name__ == "__main__":
    unittest.main()
