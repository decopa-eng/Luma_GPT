#!/usr/bin/env python3
"""Static schema/shape fixtures for the private native ABI observation.

These do not compile target code, inspect a real target object, or attest an
ABI match. Actual section content must be decoded from the target object.
"""
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]
PROBE = ROOT / "firmware/main/qualification_sdk_abi.inc"

FIELDS = (
    ("magic", "0x4c414249U"), ("schema", "1U"), ("words", "40U"),
    ("target", "1U"), ("picolibc_major", "__PICOLIBC__"),
    ("picolibc_minor", "__PICOLIBC_MINOR__"),
    ("picolibc_patch", "__PICOLIBC_PATCHLEVEL__"),
    ("config_picolibc", "CONFIG_LIBC_PICOLIBC"),
    ("config_newlib_compat", "newlib_compat"), ("little_endian", "1U"),
    ("char_bit", "CHAR_BIT"), ("sizeof_char", "sizeof(char)"),
    ("sizeof_short", "sizeof(short)"), ("sizeof_int", "sizeof(int)"),
    ("sizeof_long", "sizeof(long)"), ("sizeof_long_long", "sizeof(long long)"),
    ("sizeof_void_ptr", "sizeof(void*)"), ("sizeof_size_t", "sizeof(std::size_t)"),
    ("sizeof_ptrdiff_t", "sizeof(std::ptrdiff_t)"),
    ("sizeof_intptr_t", "sizeof(std::intptr_t)"),
    ("sizeof_uintptr_t", "sizeof(std::uintptr_t)"), ("sizeof_float", "sizeof(float)"),
    ("sizeof_double", "sizeof(double)"), ("sizeof_long_double", "sizeof(long double)"),
    ("alignof_void_ptr", "alignof(void*)"), ("alignof_uint64_t", "alignof(std::uint64_t)"),
    ("alignof_max_align_t", "alignof(std::max_align_t)"),
    ("sizeof_time_t", "sizeof(std::time_t)"),
    ("time_t_signed", "std::is_signed_v<std::time_t> ? 1U : 0U"),
    ("sizeof_clock_t", "sizeof(std::clock_t)"), ("sizeof_off_t", "sizeof(::off_t)"),
    ("off_t_signed", "std::is_signed_v<::off_t> ? 1U : 0U"),
    ("sizeof_fpos_t", "sizeof(std::fpos_t)"), ("sizeof_FILE_ptr", "sizeof(std::FILE*)"),
    ("sizeof_timespec", "sizeof(::timespec)"), ("alignof_timespec", "alignof(::timespec)"),
    ("offsetof_timespec_sec", "offsetof(::timespec, tv_sec)"),
    ("offsetof_timespec_nsec", "offsetof(::timespec, tv_nsec)"),
    ("sizeof_timespec_sec", "sizeof(decltype(::timespec::tv_sec))"),
    ("sizeof_timespec_nsec", "sizeof(decltype(::timespec::tv_nsec))"),
)


def check_schema(text: str) -> None:
    section = '[[gnu::used, gnu::section(".rodata.luma_qualification_abi"), gnu::aligned(4)]]'
    declaration = "static constexpr std::uint32_t abi_words[] = {"
    marker = section + "\n" + declaration
    if text.count(marker) != 1:
        raise ValueError("expected one immutable, used named ABI record")
    block, end, _ = text.split(marker, 1)[1].partition("};")
    if not end:
        raise ValueError("missing record terminator")
    observed = []
    for line in block.splitlines():
        if not line.strip():
            continue
        match = re.fullmatch(r"\s*(.+),\s*//\s*(\w+)\s*", line)
        if not match:
            raise ValueError("record requires one schema field per line")
        observed.append((match.group(2), match.group(1)))
    if tuple(observed) != FIELDS:
        raise ValueError("ABI record field order/expression/count differs from schema 1")
    if "static_assert(sizeof(abi_words) == 160 && sizeof(abi_words) / sizeof(abi_words[0]) == 40);" not in text:
        raise ValueError("ABI record byte/word static assertion missing")
    for pin in (
        "#include <picolibc.h>",
        "!defined(LUMA_QUALIFICATION_ONLY)", "!defined(ESP_PLATFORM)",
        "!defined(CONFIG_IDF_TARGET_ESP32)", "defined(CONFIG_IDF_TARGET_ESP32C3)",
        "!defined(__XTENSA__)", "CONFIG_LIBC_PICOLIBC != 1",
        "defined(CONFIG_LIBC_NEWLIB) && CONFIG_LIBC_NEWLIB != 0",
        "__PICOLIBC__ == 1 && __PICOLIBC_MINOR__ == 8 &&",
        "__PICOLIBC_PATCHLEVEL__ == 10", "std::endian::native == std::endian::little",
        "sizeof(long) == 4 && sizeof(long long) == 8 && sizeof(void*) == 4",
    ):
        if pin not in text:
            raise ValueError("missing qualification guard or ABI pin")


class AbiProbeSchema(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = PROBE.read_text(encoding="utf-8")

    def test_candidate_shape(self):
        self.assertEqual(len(FIELDS), 40)
        self.assertEqual(len({field for field, _ in FIELDS}), 40)
        check_schema(self.source)

    def test_wrong_magic(self):
        with self.assertRaisesRegex(ValueError, "field order/expression/count"):
            check_schema(self.source.replace("0x4c414249U", "0xaaaaaaaaU", 1))

    def test_wrong_count(self):
        with self.assertRaisesRegex(ValueError, "field order/expression/count"):
            check_schema(self.source.replace("40U, // words", "39U, // words", 1))

    def test_swapped_layout_fields(self):
        good = "    sizeof(float), // sizeof_float\n    sizeof(double), // sizeof_double"
        bad = "    sizeof(double), // sizeof_double\n    sizeof(float), // sizeof_float"
        self.assertIn(good, self.source)
        with self.assertRaisesRegex(ValueError, "field order/expression/count"):
            check_schema(self.source.replace(good, bad, 1))

    def test_missing_used_attribute(self):
        with self.assertRaisesRegex(ValueError, "immutable, used"):
            check_schema(self.source.replace("gnu::used, ", "", 1))

    def test_wrong_section(self):
        with self.assertRaisesRegex(ValueError, "immutable, used"):
            check_schema(self.source.replace(".rodata.luma_qualification_abi", ".rodata.other", 1))

    def test_missing_libc_pin(self):
        with self.assertRaisesRegex(ValueError, "guard or ABI pin"):
            check_schema(self.source.replace("__PICOLIBC_PATCHLEVEL__ == 10", "__PICOLIBC_PATCHLEVEL__ == 9", 1))

    def test_missing_record_assertion(self):
        with self.assertRaisesRegex(ValueError, "static assertion missing"):
            check_schema(self.source.replace("static_assert(sizeof(abi_words) == 160", "static_assert(sizeof(abi_words) == 159", 1))


if __name__ == "__main__":
    unittest.main()
