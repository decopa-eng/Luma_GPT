"""Verify deterministic metadata and compile isolated schema faults."""
import json
import pathlib
import subprocess
import sys
import tempfile


def main():
    root = pathlib.Path(sys.argv[1]).resolve(strict=True)
    compiler = pathlib.Path(sys.argv[2]).absolute()
    exporter = pathlib.Path(sys.argv[3]).resolve(strict=True)
    def export():
        return subprocess.check_output([str(exporter), "--metadata"], timeout=10)
    actual = export()
    if actual != export():
        raise AssertionError("metadata not deterministic")
    expected = {"fixture_only": True, "effects": [
        {"id": "fixture-a", "label_key": "label-a", "schema": 1, "algorithm": 2,
         "min_pixels": 2, "state_bytes": 0, "scratch_bytes": 0, "parameters": [
             {"id": "speed", "unit": "units", "min": -10, "max": 10, "default": 0, "step": 2},
             {"id": "level", "unit": "units", "min": 0, "max": 255, "default": 100, "step": 1}]},
        {"id": "fixture-b", "label_key": "label-b", "schema": 2, "algorithm": 1,
         "min_pixels": 1, "state_bytes": 16, "scratch_bytes": 8, "parameters": []}]}
    if json.loads(actual) != expected:
        raise AssertionError("metadata golden mismatch")
    print("metadata deterministic, exact golden PASS")
    effects = "firmware/components/effects/include"
    contracts = "firmware/components/contracts/include"
    registry = effects + "/luma/effects/registry.hpp"
    geometry = contracts + "/luma/contracts/geometry.hpp"
    test = root / "tests/unit/registry_test.cpp"
    cases = (
        ("duplicate input", registry, "|| seen[i] ", "", 3),
        ("schema bypass", registry, "schema != e->schema", "(void(schema), false)", 4),
        ("geometry bypass", geometry, "geometry != Geometry::strip", "(void(geometry), false)", 6),
        ("range boundary bypass", geometry, "count > capacity - start", "false", 7),
        ("duplicate label", registry, " || entries[j].label_key == e.label_key", "", 8),
    )
    with tempfile.TemporaryDirectory(prefix="luma-registry-") as temp:
        work = pathlib.Path(temp)
        binary = work / "probe"
        flags = [str(compiler), "-std=c++20", "-Os", "-fno-exceptions", "-fno-rtti",
                 "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Werror",
                 "-I", str(work), "-I", str(root / effects), "-I", str(root / contracts)]
        for name, path, anchor, replacement, expected_exit in cases:
            original = (root / path).read_text(encoding="utf-8")
            if original.count(anchor) != 1:
                raise AssertionError(f"{name}: missing/ambiguous anchor")
            header = work / path.split("/include/", 1)[1]
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text(original.replace(anchor, replacement), encoding="utf-8")
            subprocess.run([*flags, str(test), "-o", str(binary)], check=True, timeout=30)
            run = subprocess.run([str(binary)], check=False, timeout=10)
            if run.returncode != expected_exit:
                raise AssertionError(f"{name}: expected {expected_exit}, got {run.returncode}")
            header.unlink()
            print(f"{name}: rejected (exit {expected_exit})")
        # A duplicate-ID catalog must fail specifically at registry instantiation.
        bad = work / "invalid.cpp"
        bad.write_text('''#include "luma/effects/registry.hpp"
using namespace luma::effects;
inline constexpr std::array c{Descriptor{"a","x",1,1,1,0,0,{}}, Descriptor{"a","y",1,1,1,0,0,{}}};
int main() { return Registry<c>::find("a") != nullptr; }
''', encoding="utf-8")
        run = subprocess.run([*flags, str(bad), "-o", str(binary)], capture_output=True, text=True, timeout=30)
        if run.returncode == 0 or "invalid effect catalog" not in run.stderr:
            raise AssertionError("duplicate catalog did not fail at required static assertion")
        print("duplicate catalog: expected static assertion PASS")
    print("registry fixtures: 5 runtime mutants + 1 compile rejection PASS")


if __name__ == "__main__":
    main()
