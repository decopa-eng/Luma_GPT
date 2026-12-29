"""Compile isolated board policy defects and require exact test exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    relative = "luma/simulator/virtual_board.hpp"
    original = (root / "simulator/include" / relative).read_text(encoding="utf-8")
    cases = (
        ("wrong target", "observed.target != target ||", "", 2),
        ("wrong revision", "observed.minor != 1 || ", "", 4),
        ("epoch reuse", "epoch <= epoch_", "epoch < epoch_", 7),
        ("GPIO veto bypass", "return Status::unsupported;\n    }\nprivate:", "return Status::ok;\n    }\nprivate:", 9),
        ("expired observation", "now - sampled_at_ > max_age_us", "(void(max_age_us), false)", 10),
        ("invalid sample retains old", "observation_.reset();\n        if (!caps_ || sample.epoch", "if (!caps_ || sample.epoch", 12),
    )
    with tempfile.TemporaryDirectory(prefix="luma-board-mutants-") as temp:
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
                            str(root / "firmware/components/contracts/include"),
                            str(root / "tests/unit/virtual_board_test.cpp"), "-o", str(binary)],
                           check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            print(f"{name}: rejected (exit {expected})")
    print(f"virtual board mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
