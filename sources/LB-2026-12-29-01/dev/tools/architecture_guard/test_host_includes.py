"""Compile real fixture headers; require the specific guard rejection."""
import json
from pathlib import Path
import sys
import tempfile

from host_includes import Violation, check_entry


def main():
    repo, compiler = Path(sys.argv[1]), Path(sys.argv[2]).resolve(strict=True)
    graph = json.loads((repo / "docs/architecture/dependency-policy.json").read_text())["dependencies"]
    cases = [
        ("allowed", "domain", "contracts", "include", None),
        ("cycle", "contracts", "domain", "include", "forbidden edge: contracts -> domain"),
        ("noncycle", "control", "effects", "include", "forbidden edge: control -> effects"),
        ("private", "domain", "contracts", "src", "private include: domain -> contracts"),
        ("unknown", "domain", "rogue", "include", "unknown component:"),
        ("test private", "test", "contracts", "src", "private include: test -> contracts"),
        ("transitive", "render", "effects", "include", None),
        ("wrong standard", "domain", "contracts", "include", "host language flags"),
        ("bad compiler flags", "domain", "contracts", "include", "forbidden host compiler flags"),
        ("simulator contract", "simulator", "contracts", "include", None),
        ("firmware simulator", "contracts", "simulator", "include", "forbidden edge: contracts -> simulator"),
        ("test simulator", "test", "simulator", "include", None),
        ("simulator platform", "simulator", "platform", "include", "forbidden edge: simulator -> platform"),
        ("test private simulator", "test", "simulator", "src", "private include: test -> simulator"),
    ]
    for name, owner, target, access, expected in cases:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            source_dir = {"test": "tests/unit", "simulator": "simulator/src"}.get(owner, f"firmware/components/{owner}/src")
            target_dir = "simulator" if target == "simulator" else f"firmware/components/{target}"
            source = root / source_dir / "probe.cpp"
            header = root / target_dir / access / "probe.hpp"
            source.parent.mkdir(parents=True)
            header.parent.mkdir(parents=True)
            source.write_text('#include "probe.hpp"\nint main() {}\n')
            header.write_text("#pragma once\n")
            if name == "transitive":
                nested = root / "firmware/components/domain/include/nested.hpp"
                nested.parent.mkdir(parents=True)
                nested.write_text("#pragma once\n")
                header.write_text(f'#pragma once\n#include "{nested}"\n')
            argv = [str(compiler), "-std=c++20", "-fno-exceptions", "-fno-rtti",
                    "-I" + str(header.parent), "-o", "probe.o", "-c", str(source)]
            if name == "wrong standard":
                argv[1] = "-std=c++23"
            if name == "bad compiler flags":
                argv.insert(4, "-ffast-math")
            entry = {"directory": str(root), "file": str(source), "arguments": argv}
            try:
                count = check_entry(entry, root, graph, compiler)
            except Violation as exc:
                if expected is None or not str(exc).startswith(expected):
                    raise AssertionError(f"{name}: unexpected rejection: {exc}") from exc
                print(f"{name}: rejected ({expected})")
            else:
                if expected is not None or count != (2 if name == "transitive" else 1):
                    raise AssertionError(f"{name}: unexpected acceptance/count {count}")
                print(f"{name}: accepted ({count} edges)")
    # Native owner tests are intentionally placed WITHIN firmware/main/tests.
    # Do not weaken the private-header guard to allow tests/unit -> app.
    native_cases = [
        ("app native internal", "firmware/main/tests/native_probe.cpp",
         "firmware/main/mqtt_native_receive.hpp", None, 0),
        ("test native private rejected", "tests/unit/native_probe.cpp",
         "firmware/main/mqtt_native_receive.hpp", "private include: test -> app", 0),
        ("old unit filename not privileged", "tests/unit/mqtt_native_receive_test.cpp",
         "firmware/main/mqtt_native_receive.hpp", "private include: test -> app", 0),
        ("production app private rejected", "firmware/components/domain/src/probe.cpp",
         "firmware/main/mqtt_native_receive.hpp", "private include: domain -> app", 0),
    ]
    for name, src_path, hdr_path, expected, count_expected in native_cases:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            source, header = root / src_path, root / hdr_path
            source.parent.mkdir(parents=True, exist_ok=True)
            header.parent.mkdir(parents=True, exist_ok=True)
            source.write_text('#include "' + header.name + '"\nint main() {}\n')
            header.write_text('#pragma once\n')
            argv = [str(compiler), "-std=c++20", "-fno-exceptions", "-fno-rtti",
                    "-I" + str(header.parent), "-o", "probe.o", "-c", str(source)]
            entry = {"directory": str(root), "file": str(source), "arguments": argv}
            try:
                count = check_entry(entry, root, graph, compiler)
            except Violation as exc:
                if expected is None or not str(exc).startswith(expected):
                    raise AssertionError(f"{name}: unexpected rejection: {exc}") from exc
                print(f"{name}: rejected ({expected})")
            else:
                if expected is not None or count != count_expected:
                    raise AssertionError(f"{name}: unexpected acceptance/count {count}")
                print(f"{name}: accepted ({count} cross-module edges)")
    print(f"host include guard fixtures: {len(cases)+len(native_cases)} PASS")


if __name__ == "__main__":
    main()
