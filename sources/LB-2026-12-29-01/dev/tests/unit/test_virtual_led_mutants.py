"""Compile isolated VirtualLed mutants and require the precise test exit code."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    source = root / "simulator/include/luma/simulator/virtual_led.hpp"
    test = root / "tests/unit/virtual_led_test.cpp"
    original = source.read_text(encoding="utf-8")
    cases = (
        ("lost pixel copy", "staging_[i] = pixels[i]", "staging_[i] = Pixel{}", 6),
        ("deadline equality bypass", "now >= deadline_", "now > deadline_", 8),
        ("dropped completion accepted", "now < due_ || fault_ == TxFault::drop", "now < due_", 11),
        ("stale token bypass", "!active_ || token != *active_ || lease_.phase() != contracts::TxPhase::in_flight",
         "!active_ || lease_.phase() != contracts::TxPhase::in_flight", 7),
    )
    with tempfile.TemporaryDirectory(prefix="luma-led-mutants-") as temp:
        work = pathlib.Path(temp)
        header = work / "luma/simulator/virtual_led.hpp"
        header.parent.mkdir(parents=True)
        binary = work / "probe"
        for name, anchor, replacement, expected in cases:
            if original.count(anchor) != 1:
                raise AssertionError(f"{name}: missing/ambiguous mutation anchor")
            header.write_text(original.replace(anchor, replacement), encoding="utf-8")
            subprocess.run([str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                            "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                            "-I", str(work), "-I", str(root / "simulator/include"), "-I",
                            str(root / "firmware/components/contracts/include"), str(test),
                            "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            print(f"{name}: rejected (exit {expected})")
    print(f"virtual LED mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
