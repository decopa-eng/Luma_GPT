"""Compile isolated frame/scene faults and require exact failing assertions."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    frame = "firmware/components/render/include/luma/render/frame_slot.hpp"
    scene = "firmware/components/control/include/luma/control/light_scene_owner.hpp"
    cases = (
        ("applied revision ignored", frame, " && applied_revision == other.applied_revision", "", 3),
        ("off fence ignored", frame, "request.off_fence == other.request.off_fence && ", "", 18),
        ("lost pixel copy", frame, "data_[i] = pixels[i]", "data_[i] = {}", 5),
        ("pending TX misreported", frame, " || phase() == Phase::in_flight", "", 8),
        ("applied exhaustion veto lost", scene, "            exhausted_ = true;", "", 17),
    )
    with tempfile.TemporaryDirectory(prefix="luma-frame-mutants-") as temp:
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
                            "-I", str(work), "-I", str(root / "firmware/components/contracts/include"),
                            "-I", str(root / "firmware/components/control/include"), "-I",
                            str(root / "firmware/components/render/include"),
                            str(root / "tests/unit/frame_slot_test.cpp"), "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            header.unlink()
            print(f"{name}: rejected (exit {expected})")
    print(f"frame slot mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
