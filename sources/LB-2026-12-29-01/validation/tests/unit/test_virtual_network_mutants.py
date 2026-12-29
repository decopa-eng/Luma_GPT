"""Compile isolated synthetic link faults and require exact test exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    relative = "luma/simulator/virtual_network.hpp"
    original = (root / "simulator/include" / relative).read_text(encoding="utf-8")
    cases = (
        ("premature readiness", "signals_ == 7", "signals_ != 0", 3),
        ("retained command bypass", "if (retained ||", "if ((retained && false) ||", 4),
        ("full queue bypass", "if (count_ == Capacity) return Status::busy;", "", 6),
        ("expiry equality bypass", "now >= entry.delivery.expires_us", "now > entry.delivery.expires_us", 9),
        ("dropped delivery accepted", "if (entry.fault == DeliveryFault::drop)", "if (false)", 10),
        ("epoch reuse", "epoch <= epoch_", "epoch < epoch_", 12),
    )
    with tempfile.TemporaryDirectory(prefix="luma-network-mutants-") as temp:
        work = pathlib.Path(temp)
        header = work / relative
        header.parent.mkdir(parents=True)
        binary = work / "probe"
        for name, anchor, replacement, expected in cases:
            if original.count(anchor) != 1:
                raise AssertionError(f"{name}: missing/ambiguous anchor")
            header.write_text(original.replace(anchor, replacement), encoding="utf-8")
            subprocess.run([str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                            "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                            "-I", str(work), "-I", str(root / "simulator/include"), "-I",
                            str(root / "firmware/components/contracts/include"), "-I",
                            str(root / "firmware/components/control/include"),
                            str(root / "tests/unit/virtual_network_test.cpp"), "-o", str(binary)],
                           check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            print(f"{name}: rejected (exit {expected})")
    print(f"virtual network mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
