"""Compile isolated palette and effect faults, checking exact test exits."""
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    domain = "firmware/components/domain/include"
    effects = "firmware/components/effects/include"
    palette = domain + "/luma/domain/palette.hpp"
    basic = effects + "/luma/effects/basic_effects.hpp"
    cases = (
        ("palette rounding", palette, "+ width/2U", "+ 0U", 2),
        ("duplicate stop", palette, "stops[i].position<=stops[i-1].position", "stops[i].position<stops[i-1].position", 3),
        ("lost stop copy", palette, "stops_[i]=stops[i]", "stops_[i]={stops[i].position,{}}", 2),
        ("wrong gradient position", basic, "+(count-1U)/2U", "+0U", 12),
        ("solid fill lost", basic, "sink(i,*color)", "sink(i,domain::LinearRgb16{color->r,0,0})", 17),
        ("schema bypass", basic, "schema!=descriptor->schema", "(void(schema),false)", 18),
    )
    with tempfile.TemporaryDirectory(prefix="luma-basic-mutants-") as temp:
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
                            "-I", str(work), "-I", str(root / domain), "-I", str(root / effects),
                            "-I", str(root / "firmware/components/contracts/include"),
                            str(root / "tests/unit/basic_effects_test.cpp"), "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected:
                raise AssertionError(f"{name}: expected {expected}, got {run.returncode}")
            header.unlink()
            print(f"{name}: rejected (exit {expected})")
    print(f"basic effects mutants: {len(cases)} PASS")


if __name__ == "__main__":
    main()
