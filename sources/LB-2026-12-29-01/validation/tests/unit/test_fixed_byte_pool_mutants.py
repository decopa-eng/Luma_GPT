"""Compile isolated pool and allocation-fault mutants; require exact exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    pool = "firmware/components/resources/include/luma/resources/fixed_byte_pool.hpp"
    fault = "simulator/include/luma/simulator/allocation_fault.hpp"
    cases = (
        ("unaligned credit", pool, "static_cast<std::uint32_t>(block_bytes)", "static_cast<std::uint32_t>(Bytes)", 1),
        ("staged read", pool, "if (!slot || !slot->committed) return Status::conflict;\n        if (out.size()", "if (!slot) return Status::conflict;\n        if (out.size()", 2),
        ("lost copy", pool, "slot.block.data[i] = input[i]", "slot.block.data[i] = 0", 7),
        ("stale read", pool, "return slot.sequence == h.sequence ? &slot : nullptr;", "return &slot;", 24),
        ("missing injected fault", fault, "return remaining_ == 0 ? contracts::Status::resource_limit : contracts::Status::ok;", "return contracts::Status::ok;", 23),
    )
    with tempfile.TemporaryDirectory(prefix="luma-pool-mutants-") as temp:
        work = pathlib.Path(temp)
        for name, path, anchor, replacement, expected in cases:
            original = (root / path).read_text(encoding="utf-8")
            if original.count(anchor) != 1:
                raise AssertionError(f"{name}: missing/ambiguous anchor")
            header = work / path.split("/include/", 1)[1]
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text(original.replace(anchor, replacement), encoding="utf-8")
            binary = work / "probe"
            subprocess.run([str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                            "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                            "-I", str(work), "-I", str(root / "simulator/include"), "-I",
                            str(root / "firmware/components/contracts/include"), "-I",
                            str(root / "firmware/components/resources/include"),
                            str(root / "tests/unit/fixed_byte_pool_test.cpp"), "-o", str(binary)],
                           check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            header.unlink()
            print(f"{name}: rejected (exit {expected})")
    print(f"fixed byte pool mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
