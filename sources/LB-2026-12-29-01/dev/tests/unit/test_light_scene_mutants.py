"""Compile isolated light scene mutants and require exact failing assertions."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    source = root / "firmware/components/control/include/luma/control/light_scene_owner.hpp"
    test = root / "tests/unit/light_scene_owner_test.cpp"
    original = source.read_text(encoding="utf-8")
    cases = (
        ("brightness cap bypass", "effective > intent.preferred_brightness || ", "", 1),
        ("same-stamp color mismatch bypass", "current.color != old.color || ", "", 6),
        ("old fence render bypass", "current.stamp.off_fence != committed_->scene.request_stamp.off_fence ||", "", 14),
        ("same-stamp effect mismatch bypass", "current.effect != old.effect || ", "", 25),
    )
    with tempfile.TemporaryDirectory(prefix="luma-scene-mutants-") as temp:
        work = pathlib.Path(temp)
        header = work / "luma/control/light_scene_owner.hpp"
        header.parent.mkdir(parents=True)
        binary = work / "probe"
        for name, anchor, replacement, expected in cases:
            if original.count(anchor) != 1:
                raise AssertionError(f"{name}: missing/ambiguous mutation anchor")
            header.write_text(original.replace(anchor, replacement), encoding="utf-8")
            subprocess.run([str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                            "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                            "-I", str(work), "-I", str(root / "firmware/components/control/include"),
                            "-I", str(root / "firmware/components/contracts/include"), str(test),
                            "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            print(f"{name}: rejected (exit {expected})")
    print(f"light scene mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
