"""Compile isolated microphone/DSP defects and require exact test exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    mic = "simulator/include/luma/simulator/virtual_microphone.hpp"
    dsp = "firmware/components/audio_dsp/include/luma/audio_dsp/audio_levels.hpp"
    cases = (
        ("capture without consent", mic, "if (!active_) return Status::unauthorized;", "if (false) return Status::unauthorized;", 1),
        ("stale block before capture", mic, "now < next_due", "now <= next_due", 7),
        ("reused epoch", mic, "epoch <= epoch_ || ", "", 11),
        ("missed hop accepted", mic, "now >= following", "now > following", 15),
        ("peak overflow", dsp, "if (mag > peak) peak = mag;", "if (mag > peak) peak = mag == 32768 ? 32767 : mag;", 16),
    )
    with tempfile.TemporaryDirectory(prefix="luma-mic-mutants-") as temp:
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
                            str(root / "firmware/components/audio_dsp/include"),
                            str(root / "tests/unit/virtual_microphone_test.cpp"), "-o", str(binary)],
                           check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            header.unlink()
            print(f"{name}: rejected (exit {expected})")
    print(f"virtual microphone mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
