"""Compile isolated board policy defects and require exact test exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    board_rel = "luma/simulator/virtual_board.hpp"
    profile_rel = "luma/contracts/reference_board_profile.hpp"
    sources = {
        board_rel: (root / "simulator/include" / board_rel).read_text(encoding="utf-8"),
        profile_rel: (root / "firmware/components/contracts/include" / profile_rel).read_text(encoding="utf-8"),
    }
    cases = (
        (profile_rel, "wrong family", "probe.family == ref.family && ", "", 2),
        (profile_rel, "wrong major revision", "probe.revision_full == ref.revision_full",
         "probe.revision_full % 100U == ref.revision_full % 100U", 3),
        (profile_rel, "wrong minor revision", "probe.revision_full == ref.revision_full",
         "probe.revision_full / 100U == ref.revision_full / 100U", 4),
        (profile_rel, "wrong flash capacity", "probe.flash_bytes == ref.flash_bytes && ", "", 5),
        (board_rel, "wrong profile", "observed.profile != profile_ ||\n            ", "", 6),
        (profile_rel, "wrong JEDEC", "probe.jedec == ref.jedec &&", "", 18),
        (profile_rel, "wrong crystal", "probe.crystal_khz == ref.crystal_khz", "true", 19),
        (board_rel, "epoch reuse", "epoch <= epoch_", "epoch < epoch_", 7),
        (board_rel, "GPIO veto bypass", "return Status::unsupported;\n    }\nprivate:",
         "return Status::ok;\n    }\nprivate:", 9),
        (board_rel, "expired observation", "now - sampled_at_ > max_age_us", "(void(max_age_us), false)", 10),
        (board_rel, "invalid sample retains old", "observation_.reset();\n        if (!caps_ || sample.epoch",
         "if (!caps_ || sample.epoch", 12),
    )
    with tempfile.TemporaryDirectory(prefix="luma-board-mutants-") as temp:
        for index, (relative, name, anchor, replacement, expected) in enumerate(cases):
            work = pathlib.Path(temp) / str(index)
            header = work / relative
            header.parent.mkdir(parents=True)
            binary = work / "probe"
            original = sources[relative]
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
