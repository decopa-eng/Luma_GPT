"""Compile isolated power model faults and test actual-byte fail-closed recheck."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    relative = "luma/render/power_governor.hpp"
    original = (root / "firmware/components/render/include" / relative).read_text(encoding="utf-8")
    cases = (
        ("shared load omitted", "std::uint64_t{total.shared_uA} * 255U", "0", 1),
        ("red coefficient misapplied", "std::uint64_t{p.red_uA} * pixel.r", "std::uint64_t{p.green_uA} * pixel.r", 1),
        ("port constraint skipped", "constrain(e, base, dynamic, p.limit_uA);", "", 3),
        ("total constraint skipped", "constrain(e, total_base, total_dynamic, total.limit_uA);", "", 4),
        ("idle veto skipped", "if (!initial.get()->idle_fits)", "if (false)", 5),
        ("fraction truncated", " + (numerator % 255U != 0 ? 1U : 0U)", "", 1),
    )
    def mutate(source, anchor, replacement):
        if source.count(anchor) != 1:
            raise AssertionError(f"missing/ambiguous anchor: {anchor}")
        return source.replace(anchor, replacement)
    with tempfile.TemporaryDirectory(prefix="luma-power-mutants-") as temp:
        work = pathlib.Path(temp)
        header = work / relative
        header.parent.mkdir(parents=True)
        binary = work / "probe"
        def run(source, args=()):
            header.write_text(source, encoding="utf-8")
            subprocess.run([str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                            "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                            "-I", str(work), *[arg for group in ("render", "contracts", "domain", "effects")
                            for arg in ("-I", str(root / "firmware/components" / group / "include"))],
                            str(root / "tests/unit/power_governor_test.cpp"), "-o", str(binary)],
                           check=True, timeout=30)
            return subprocess.run([str(binary), *args], check=False, timeout=10).returncode
        for name, anchor, replacement, expected in cases:
            actual = run(mutate(original, anchor, replacement))
            if actual != expected:
                raise AssertionError(f"{name}: expected {expected}, got {actual}")
            print(f"{name}: rejected (exit {expected})")
        broken_scale = mutate(original, "return static_cast<std::uint8_t>(std::uint32_t{code} * factor / full);",
                              "return (static_cast<void>(factor), code);")
        if run(broken_scale, ("--fault-probe",)) != 0:
            raise AssertionError("actual-code recheck failed to reject broken scaler")
        print("broken scaler: driver_fault and zero codes verified")
        bypass = mutate(broken_scale, "!final.get()->estimate.within_limits", "false")
        if run(bypass, ("--fault-probe",)) != 80:
            raise AssertionError("recheck bypass not detected at expected assertion")
        print("broken scaler + recheck bypass: rejected (exit 80)")
    print("power governor fixtures: 6 exact-exit mutants + 2 recheck probes PASS")


if __name__ == "__main__":
    main()
