"""Compile isolated pacing defects and require exact failing assertions."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    relative = "luma/render/frame_pacer.hpp"
    original = (root / "firmware/components/render/include" / relative).read_text(encoding="utf-8")
    cases = (
        ("rounded-down deadline", "+ 59U", "+ 0U", 2),
        ("duplicate tick", "index < opportunities_", "index + 1U < opportunities_", 2),
        ("late completion accepted", "now >= ticket.deadline_us", "now > ticket.deadline_us", 5),
        ("skipped tick lost", "opportunities_ = index + 1U;", "++opportunities_;", 6),
        ("foreign ticket accepted", "if (!pending_ || ticket != *pending_)", "if (!pending_ || ticket.index != pending_->index)", 8),
        ("clock regression accepted", "now < last_now_) { fail();", "false) { fail();", 10),
        ("expired submit permitted", "now < ticket.deadline_us;", "now <= ticket.deadline_us;", 30),
    )
    with tempfile.TemporaryDirectory(prefix="luma-pacer-mutants-") as temp:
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
                            "-I", str(work), *[arg for group in ("render", "contracts", "domain", "effects", "control")
                            for arg in ("-I", str(root / "firmware/components" / group / "include"))],
                            "-I", str(root / "simulator/include"), str(root / "tests/unit/frame_pacer_test.cpp"),
                            "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            print(f"{name}: rejected (exit {expected})")
    print(f"frame pacer mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
