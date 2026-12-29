"""Compile each isolated weakened encoder and require the exact oracle failure."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
platform = root / "firmware/components/platform/include"
contracts = root / "firmware/components/contracts/include"
relative = pathlib.Path("luma/platform/ws2812_wire.hpp")
original = (platform / relative).read_text()
mutants = [
    ("channel order", "channel==0?p.g:(channel==1?p.r:p.b)", "channel==0?p.r:(channel==1?p.g:p.b)", 16),
    ("bit order", "7U-static_cast<unsigned>(cursor_%8)", "static_cast<unsigned>(cursor_%8)", 16),
    ("reset duration", "350000ULL * hz", "280001ULL * hz", 1),
    ("rounding", "+ 500000000ULL", "+ 0ULL", 6),
    ("resolution cap", "hz > 80000000U", "hz > 80000001U", 41),
    ("chunk cap", "out.size()>MaxChunk", "out.size()>MaxChunk+1", 11),
    ("immutable copy", "pixels_[i]=source[i]", "pixels_[i]=WireRgb8{}", 16),
    ("stale token", "token!=active_) return R::failure", "token.epoch!=active_.epoch) return R::failure", 13),
    ("early completion", "if (!encoded_) event.status=Status::driver_fault;", "", 23),
]
for name, old, new, expected in mutants:
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as directory:
        tmp = pathlib.Path(directory)
        header = tmp / relative
        header.parent.mkdir(parents=True)
        header.write_text(original.replace(old, new, 1))
        binary = tmp / "test"
        subprocess.run([compiler, "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                        "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                        "-I", str(tmp), "-I", str(contracts),
                        str(root / "tests/unit/ws2812_wire_test.cpp"), "-o", str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=10)
        if result.returncode != expected:
            raise SystemExit(f"{name}: expected {expected}, got {result.returncode}")
        print(f"{name}: rejected at {expected}")
