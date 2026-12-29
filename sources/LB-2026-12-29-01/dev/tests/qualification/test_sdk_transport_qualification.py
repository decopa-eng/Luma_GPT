"""Inert/static fixtures for the separate SDK transport candidate; no SDK is run."""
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
import qualify_sdk_transport as q


def config():
    return b'''CONFIG_IDF_TARGET="esp32"
CONFIG_IDF_TARGET_ESP32=y
CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
CONFIG_COMPILER_OPTIMIZATION_SIZE=y
CONFIG_LIBC_PICOLIBC=y
CONFIG_ESP_TLS_USING_MBEDTLS=y
CONFIG_HTTPD_WS_SUPPORT=y
CONFIG_HTTPD_WS_STRICTER_RFC6455=y
CONFIG_HTTPD_WS_PRE_HANDSHAKE_CB_SUPPORT=y
CONFIG_HTTPD_WS_POST_HANDSHAKE_CB_SUPPORT=y
CONFIG_MBEDTLS_HAVE_TIME=y
CONFIG_MBEDTLS_HAVE_TIME_DATE=y
CONFIG_MBEDTLS_SSL_PROTO_TLS1_2=y
CONFIG_PARTITION_TABLE_CUSTOM=y
CONFIG_PARTITION_TABLE_MD5=y
CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="../../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"
CONFIG_PARTITION_TABLE_OFFSET=0xE000
CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192
CONFIG_ESP32_REV_MIN_FULL=300
CONFIG_ESP_REV_MIN_FULL=300
CONFIG_ESP_REV_MAX_FULL=399
'''


class SdkTransportFixtures(unittest.TestCase):
    def test_static_isolation_and_call_free_source(self):
        cmake = (ROOT / q.PROJECT_PATH / "CMakeLists.txt").read_text()
        main = (ROOT / q.PROJECT_PATH / "main/CMakeLists.txt").read_text()
        source = (ROOT / q.MAIN_SOURCE).read_text()
        defaults = (ROOT / q.PROJECT_PATH / "sdkconfig.defaults").read_text()
        self.assertIn('LUMA_BUILD_MODE STREQUAL "sdk-transport-qualification"', cmake)
        self.assertIn('"$ENV{IDF_COMPONENT_MANAGER}" STREQUAL "0"', cmake)
        self.assertNotIn("EXTRA_COMPONENT_DIRS", cmake)
        self.assertNotIn("FetchContent", cmake)
        self.assertNotIn("ExternalProject", cmake)
        self.assertIn('SRCS "sdk_transport_qualification.cpp"', main)
        self.assertIn("PRIV_REQUIRES esp-tls esp_http_server esp_https_server mbedtls", main)
        self.assertIn("-std=c++20 -fno-exceptions -fno-rtti", main)
        for config in ("CONFIG_HTTPD_WS_PRE_HANDSHAKE_CB_SUPPORT", "CONFIG_HTTPD_WS_POST_HANDSHAKE_CB_SUPPORT",
                       "CONFIG_HTTPD_WS_STRICTER_RFC6455", "CONFIG_MBEDTLS_HAVE_TIME_DATE"):
            self.assertIn(config + "=y", defaults)
        for config in ("CONFIG_ESP_TLS_INSECURE", "CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY",
                       "CONFIG_ESP_TLS_SERVER_MIN_AUTH_MODE_OPTIONAL"):
            self.assertIn("# " + config + " is not set", defaults)
        for symbol in q.LINK_SYMBOLS:
            self.assertEqual(source.count("decltype(&" + symbol + ")"), 1)
            self.assertEqual(source.count("= &" + symbol + ";"), 1)
            self.assertIsNone(re.search(r"\b" + re.escape(symbol) + r"\s*\(", source))
        self.assertIn("decltype(httpd_uri_t::ws_pre_handshake_cb)", source)
        self.assertIn("decltype(httpd_uri_t::ws_post_handshake_cb)", source)
        self.assertIn("decltype(esp_tls_cfg_t::skip_common_name)", source)
        self.assertNotIn("gpio_", source)

    def test_config_profile(self):
        self.assertEqual(q.check_config(config()), (300, 399))

    def test_config_rejects_alternates_duplicates_and_unsafe_flags(self):
        for changed in (
            config().replace(b"CONFIG_HTTPD_WS_POST_HANDSHAKE_CB_SUPPORT=y", b"CONFIG_HTTPD_WS_POST_HANDSHAKE_CB_SUPPORT=n"),
            config().replace(b"CONFIG_MBEDTLS_HAVE_TIME_DATE=y", b"CONFIG_MBEDTLS_HAVE_TIME_DATE=n"),
            config() + b"CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY=y\n",
            config() + b"CONFIG_ESP_TLS_INSECURE=y\n",
            config() + b"CONFIG_ESP_TLS_SERVER_MIN_AUTH_MODE_OPTIONAL=y\n",
            config().replace(b"CONFIG_LIBC_PICOLIBC=y", b"CONFIG_LIBC_PICOLIBC=n"),
            config().replace(b"CONFIG_ESP_REV_MAX_FULL=399", b"CONFIG_ESP_REV_MAX_FULL=300"),
            config() + b"CONFIG_COMPILER_CXX_RTTI=y\n",
            config() + b"CONFIG_HTTPD_WS_SUPPORT=y\n",
            config().replace(b"../../docs/research/", b"../docs/research/"),
        ):
            with self.subTest(changed=changed[-80:]), self.assertRaises(q.Rejected):
                q.check_config(changed)

    def test_paths_fresh_separate(self):
        with tempfile.TemporaryDirectory() as tmp:
            parent = Path(tmp).resolve()
            root, sdk, output = [parent / x for x in ("luma", "sdk", "esp32")]
            for p in (root, sdk):
                p.mkdir()
            q.check_paths(root, sdk, output)
            for bad in (root / "esp32", sdk / "esp32", parent / "esp32c3"):
                with self.assertRaises(q.Rejected):
                    q.check_paths(root, sdk, bad)
            output.mkdir()
            with self.assertRaises(q.Rejected):
                q.check_paths(root, sdk, output)

    def test_map_owned_range(self):
        symbol = NS(name="esp_tls_init", value=0x1004, size=8)
        archive = "esp-idf/esp-tls/libesp-tls.a"
        member = "esp_tls.c.obj"
        text = f"Discarded input sections\n .text 0x1004 0x50 other.a(x.o)\nLinker script and memory map\n .text 0x1000 0x50 {archive}({member})\nCross Reference Table\n"
        row = q.map_member(text, symbol, archive, member, Path("/tmp/esp32"))
        self.assertEqual(row["symbol_bytes"], 8)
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
        sym = NS(name="esp_tls_init", value=0x1004, size=0, binding=1, kind=2, section=1)
        section = NS(kind=1, flags=6, addr=0x1000, offset=0x300, size=0x40)
        elf = NS(symbols=[sym], sections=[None, section], loads=[(0x300, 0x1000, 0x40)])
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

    def test_compile_db_selected_sdk_and_first_party_rows(self):
        with tempfile.TemporaryDirectory() as tmp:
            parent = Path(tmp).resolve()
            root, sdk, build, compiler = [parent / x for x in ("luma", "sdk", "esp32", "tools")]
            for p in (root, sdk, build, compiler):
                p.mkdir()
            for ext in ("gcc", "g++"):
                (compiler / ("xtensa-esp32-elf-" + ext)).write_bytes(b"inert compiler fixture")
            rows = []
            selected = [(root/q.MAIN_SOURCE, "esp-idf/main/libmain.a", "g++")]
            selected += [(sdk/src, arch, "gcc") for src, arch in q.SDK_ARCHIVES.items()]
            for source, archive, ext in selected:
                source.parent.mkdir(parents=True, exist_ok=True)
                source.write_bytes(b"inert source")
                obj = build / Path(archive).parent / "CMakeFiles/fixture.dir" / (source.name + ".obj")
                obj.parent.mkdir(parents=True, exist_ok=True)
                obj.write_bytes(b"inert object")
                flags = ["-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                         "-DLUMA_SDK_TRANSPORT_LINK_QUALIFICATION_ONLY=1"] if ext == "g++" else []
                rows.append({"directory": str(build), "file": str(source),
                             "arguments": [str(compiler / ("xtensa-esp32-elf-" + ext)), *flags,
                                           "-o", str(obj), "-c", str(source)]})
            def audit(items):
                return q.inspect_compile_db(json.dumps(items).encode(), root, sdk, build)
            result = audit(rows)
            self.assertEqual(result["first_party_translation_units"], 1)
            self.assertEqual(result["sdk_compile_db_rows"], len(q.SDK_ARCHIVES))
            self.assertEqual(set(result["selected_rows"]), {q.MAIN_SOURCE, *q.SDK_ARCHIVES})
            for invalid in (rows[:-1], rows + rows[:1]):
                with self.assertRaises(q.Rejected):
                    audit(invalid)
            rows[0]["arguments"].insert(2, "-std=c++23")
            with self.assertRaises(q.Rejected):
                audit(rows)


if __name__ == "__main__":
    unittest.main()
