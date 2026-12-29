"""Static and inert fixtures; neither SDK nor external vendors are executed."""
import json
from pathlib import Path
import re
import sys
import tempfile
from types import SimpleNamespace as NS
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import qualify_managed_components as q


def config():
    return b'''CONFIG_IDF_TARGET="esp32"
CONFIG_IDF_TARGET_ESP32=y
CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
CONFIG_COMPILER_OPTIMIZATION_SIZE=y
CONFIG_LIBC_PICOLIBC=y
CONFIG_MQTT_PROTOCOL_311=y
CONFIG_MQTT_TRANSPORT_SSL=y
CONFIG_CJSON_NESTING_LIMIT=16
CONFIG_CJSON_CIRCULAR_LIMIT=32
CONFIG_PARTITION_TABLE_CUSTOM=y
CONFIG_PARTITION_TABLE_MD5=y
CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="../../docs/research/DUAL_PARTITIONS_CANDIDATE.csv"
CONFIG_PARTITION_TABLE_OFFSET=0xE000
CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192
CONFIG_ESP32_REV_MIN_FULL=300
CONFIG_ESP_REV_MIN_FULL=300
CONFIG_ESP_REV_MAX_FULL=399
'''


class ManagedFixtures(unittest.TestCase):
    def test_static_isolation_and_call_free_source(self):
        cmake = (ROOT / q.PROJECT_PATH / "CMakeLists.txt").read_text()
        main = (ROOT / q.PROJECT_PATH / "main/CMakeLists.txt").read_text()
        source = (ROOT / q.MAIN_SOURCE).read_text()
        defaults = (ROOT / q.PROJECT_PATH / "sdkconfig.defaults").read_text()
        self.assertIn('LUMA_BUILD_MODE STREQUAL "managed-components-qualification"', cmake)
        self.assertIn('"$ENV{IDF_COMPONENT_MANAGER}" STREQUAL "0"', cmake)
        self.assertIn('set(EXTRA_COMPONENT_DIRS "${LUMA_MQTT_SOURCE};${LUMA_CJSON_COMPONENT}")', cmake)
        self.assertNotIn("FetchContent", cmake)
        self.assertNotIn("ExternalProject", cmake)
        self.assertIn("PRIV_REQUIRES mqtt cjson", main)
        self.assertIn("-std=c++20 -fno-exceptions -fno-rtti", main)
        self.assertIn("CONFIG_CJSON_NESTING_LIMIT=16", defaults)
        self.assertIn("CONFIG_CJSON_CIRCULAR_LIMIT=32", defaults)
        for symbol in q.LINK_SYMBOLS:
            self.assertEqual(source.count("decltype(&" + symbol + ")"), 1)
            self.assertEqual(source.count("= &" + symbol + ";"), 1)
            self.assertIsNone(re.search(r"\b" + re.escape(symbol) + r"\s*\(", source))
        self.assertNotIn("esp_mqtt_client_start", source)
        self.assertNotIn("mqtt://", source)
        self.assertNotIn("mqtts://", source)

    def test_config_profile(self):
        self.assertEqual(q.check_config(config()), (300, 399))

    def test_config_rejects_alternates_duplicates_and_unsafe_flags(self):
        for changed in (
            config().replace(b"CONFIG_CJSON_NESTING_LIMIT=16", b"CONFIG_CJSON_NESTING_LIMIT=1000"),
            config().replace(b"CONFIG_CJSON_CIRCULAR_LIMIT=32", b"CONFIG_CJSON_CIRCULAR_LIMIT=10000"),
            config().replace(b"CONFIG_MQTT_TRANSPORT_SSL=y", b"CONFIG_MQTT_TRANSPORT_SSL=n"),
            config().replace(b"CONFIG_MQTT_PROTOCOL_311=y", b"CONFIG_MQTT_PROTOCOL_311=n"),
            config() + b"CONFIG_MQTT_PROTOCOL_5=y\n",
            config() + b"CONFIG_MQTT_TRANSPORT_WEBSOCKET=y\n",
            config() + b"CONFIG_CJSON_NESTING_LIMIT=16\n",
            config() + b"CONFIG_COMPILER_CXX_RTTI=y\n",
            config().replace(b"../../docs/research/", b"../docs/research/"),
        ):
            with self.subTest(changed=changed[-100:]), self.assertRaises(q.Rejected):
                q.check_config(changed)

    def test_paths_fresh_separate(self):
        with tempfile.TemporaryDirectory() as tmp:
            parent = Path(tmp).resolve()
            roots = [parent / x for x in ("luma", "sdk", "mqtt", "wrapper")]
            output = parent / "esp32"
            for p in roots:
                p.mkdir()
            q.check_paths(*roots, output)
            for bad in [r / "esp32" for r in roots] + [parent / "esp32c3"]:
                with self.assertRaises(q.Rejected):
                    q.check_paths(*roots, bad)
            output.mkdir()
            with self.assertRaises(q.Rejected):
                q.check_paths(*roots, output)
            with self.assertRaises(q.Rejected):
                q.check_paths(roots[0], roots[1], roots[3], roots[2], parent / "other" / "esp32")

    def test_wrapper_requires_selected_gitlink_but_not_unrelated_submodules(self):
        with tempfile.TemporaryDirectory() as tmp:
            wrapper = Path(tmp).resolve()
            nested = wrapper / "cjson/cJSON"
            nested.mkdir(parents=True)
            (wrapper / "cjson/CMakeLists.txt").write_text("fixture")
            calls = []
            overrides = {}
            def fake_git(root, *args):
                calls.append(args)
                if args in overrides:
                    return overrides[args]
                if args == ("rev-parse", "--show-toplevel"):
                    return str(root)
                if args == ("rev-parse", "HEAD"):
                    return q.WRAPPER_COMMIT
                if args == ("rev-parse", "HEAD^{tree}"):
                    return q.WRAPPER_TREE
                if args[0] == "status":
                    return ""
                if args[0] == "ls-files":
                    return "H cjson/CMakeLists.txt\0H cjson/cJSON\0"
                if args == ("ls-tree", "HEAD", "cjson/cJSON"):
                    return "160000 commit " + q.CJSON_COMMIT + "\tcjson/cJSON"
                raise AssertionError("unexpected git operation " + str(args))
            with patch.object(q, "git_text", fake_git), patch.object(q, "observations", return_value={}), \
                 patch.object(q, "exact_vendor", return_value={"commit": q.CJSON_COMMIT}) as nested_check:
                self.assertEqual(q.wrapper_identity(wrapper)["nested_cjson"]["commit"], q.CJSON_COMMIT)
                nested_check.assert_called_once_with(nested, q.CJSON_COMMIT, q.CJSON_TREE, q.CJSON_BLOBS)
                self.assertFalse(any(a[0] == "submodule" for a in calls))
                for args, value in (
                    (("ls-tree", "HEAD", "cjson/cJSON"), "160000 commit " + "0" * 40 + "\tcjson/cJSON"),
                    (("ls-files", "-v", "-z", "--", "cjson"), "S cjson/CMakeLists.txt\0"),
                    (("status", "--porcelain", "--untracked-files=all", "--ignored", "--ignore-submodules=none", "--", "cjson"), "!! cjson/extra.h"),
                    (("rev-parse", "HEAD^{tree}"), "0" * 40),
                ):
                    with self.subTest(args=args):
                        overrides[args] = value
                        with self.assertRaises(q.Rejected):
                            q.wrapper_identity(wrapper)
                        overrides.clear()

    def test_map_wrong_owner_and_zero_ranges_rejected(self):
        symbol = NS(name="cJSON_Delete", value=0x1004, size=8)
        archive = "esp-idf/cjson/libcjson.a"
        member = "cJSON.c.obj"
        text = f"Linker script and memory map\n .text 0x1000 0x50 {archive}({member})\nCross Reference Table\n"
        build = Path("/tmp/esp32")
        self.assertEqual(q.map_member(text, symbol, archive, member, build)["symbol_bytes"], 8)
        for change in (text.replace(archive, "esp-idf/json/libjson.a"),
                       text.replace(member, "forged.c.obj"), text.replace("0x50", "0x0"),
                       text.replace("0x1000", "0x2000"),
                       text.replace("Linker script and memory map", "Discarded input sections")):
            with self.assertRaises(q.Rejected):
                q.map_member(change, symbol, archive, member, build)

    def test_all_pointer_relocations_required(self):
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


if __name__ == "__main__":
    unittest.main()
