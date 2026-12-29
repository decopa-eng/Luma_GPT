"""Build isolated storage faults; require the exact failing assertion."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    cases = (
        ("early commit marker", "virtual_storage.hpp", "if (!write(Record::marker_offset, 0))", "if (!write(Record::marker_offset, Record::committed))", 18),
        ("staged readback bypass", "virtual_storage.hpp", "if (target != candidate || !Record::inspect(target, false).ok()) return Status::driver_fault;", "", 9),
        ("CRC bypass", "storage_record.hpp", "if (get(bytes, crc_offset, 4) != storage_crc32(std::span<const std::uint8_t>(bytes).first(crc_offset)))", "if (false)", 11),
        ("duplicate generation bypass", "virtual_storage.hpp", "if (best && best->metadata.generation == record.get()->generation) return R::failure(Status::conflict);", "", 13),
    )
    with tempfile.TemporaryDirectory(prefix="luma-storage-mutants-") as temp:
        work = pathlib.Path(temp)
        for name, filename, anchor, replacement, expected in cases:
            relative = ("luma/contracts/" if filename == "storage_record.hpp" else "luma/simulator/") + filename
            original = (root / ("firmware/components/contracts/include" if filename == "storage_record.hpp" else "simulator/include") / relative).read_text(encoding="utf-8")
            if original.count(anchor) != 1:
                raise AssertionError(f"{name}: missing or ambiguous anchor")
            header = work / relative
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text(original.replace(anchor, replacement), encoding="utf-8")
            binary = work / "probe"
            subprocess.run([str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                            "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                            "-I", str(work), "-I", str(root / "simulator/include"), "-I",
                            str(root / "firmware/components/contracts/include"),
                            str(root / "tests/unit/virtual_storage_test.cpp"), "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            header.unlink()
            print(f"{name}: rejected (exit {expected})")
    print(f"virtual storage mutant fixtures: {len(cases)} PASS")


if __name__ == "__main__":
    main()
