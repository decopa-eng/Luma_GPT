"""Compile isolated color/mapping faults and require precise test exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    # Preserve the C++ driver name (clang++ may be a symlink to clang).
    compiler = pathlib.Path(sys.argv[2]).absolute()
    domain = root / "firmware/components/domain/include"
    contracts = root / "firmware/components/contracts/include"
    color = "luma/domain/linear_color.hpp"
    mapping = "luma/domain/strip_mapping.hpp"
    cases = (
        ("LUT corruption", color, "14146, 14387", "14145, 14387", 1),
        ("quantization rounding", color, "+ 128U", "+ 0U", 3),
        ("mix rounding", color, "+ 32767U", "+ 0U", 5),
        ("partial group lost", mapping, "count % group != 0 ? 1U : 0U", "0U", 8),
        ("reverse ignored", mapping, "if (reverse_) index", "if (reverse_ && false) index", 9),
        ("mirror ignored", mapping, "if (mirror_ && index", "if (mirror_ && false && index", 9),
        ("segment upper bound", mapping, "physical - start_ >= count_", "physical - start_ > count_", 11),
    )
    with tempfile.TemporaryDirectory(prefix="luma-color-mutants-") as temp:
        work = pathlib.Path(temp)
        binary = work / "probe"
        for name, path, anchor, replacement, expected in cases:
            original = (domain / path).read_text(encoding="utf-8")
            if original.count(anchor) != 1:
                raise AssertionError(f"{name}: missing/ambiguous anchor")
            header = work / path
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text(original.replace(anchor, replacement), encoding="utf-8")
            subprocess.run([str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                            "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                            "-I", str(work), "-I", str(domain), "-I", str(contracts),
                            str(root / "tests/unit/color_mapping_test.cpp"), "-o", str(binary)],
                           check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            header.unlink()
            print(f"{name}: rejected (exit {expected})")
    print(f"color mapping mutants: {len(cases)} PASS")


if __name__ == "__main__":
    main()
