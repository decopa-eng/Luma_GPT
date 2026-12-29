"""Compile isolated coordinator faults and require precise assertion exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    relative = "luma/render/output_coordinator.hpp"
    original = (root / "firmware/components/render/include" / relative).read_text(encoding="utf-8")
    cases = (
        ("boot blackout bypass", "armed_ || blackout_ ||", "armed_ ||", 1),
        ("stale source accepted", "source!=*live ||", "", 4),
        ("lost owned codes", "data_[i]=codes[i]", "data_[i]={}", 5),
        ("stale scene dispatched", "if (active_->admission!=*live)", "if (false)", 13),
        ("resource revocation bypass", "live->resource_generation!=arm_stamp_.resource_generation", "false", 26),
        ("failed send not quarantined", "(void)lease_.complete({token,Status::driver_fault});", "", 29),
        ("driver timeout equality", "now>=driver_deadline_", "now>driver_deadline_", 43),
        ("expired admission accepted", "now<a.expires_us", "now<=a.expires_us", 47),
    )
    with tempfile.TemporaryDirectory(prefix="luma-output-mutants-") as temp:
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
                            "-I", str(work), *[arg for group in ("render", "contracts", "control")
                            for arg in ("-I", str(root / "firmware/components" / group / "include"))],
                            "-I", str(root / "simulator/include"), str(root / "tests/unit/output_coordinator_test.cpp"),
                            "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            print(f"{name}: rejected (exit {expected})")
    print(f"output coordinator mutants: {len(cases)} PASS")


if __name__ == "__main__":
    main()
