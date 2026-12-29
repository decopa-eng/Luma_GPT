"""Static check of the explicit native parse-only header inventory.

No SDK shim, CMake execution, target compilation, runtime calls or board actions.
The canonical ESP32 qualification build must actually compile the entry TU.
"""
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
PROBE = "qualification_portable_headers.hpp"
MAIN_INCLUDE = f'#include "{PROBE}"'
SDK_PROBE = "qualification_sdk_apis.inc"
SDK_INCLUDE = f'#include "{SDK_PROBE}"'
ABI_PROBE = "qualification_sdk_abi.inc"
ABI_INCLUDE = f'#include "{ABI_PROBE}"'
TRACE_FLAGS = "target_compile_options(${COMPONENT_LIB} PRIVATE -std=c++20 -fno-exceptions -fno-rtti -H)"


class Rejected(ValueError):
    pass


def require(condition, reason):
    if not condition:
        raise Rejected(reason)


def check(probe, components, main_cmake, entry, expected, dependencies):
    lines = [line.strip() for line in probe.splitlines()
             if line.strip() and not line.lstrip().startswith("//")]
    require(lines and lines[0] == "#pragma once", "probe pragma")
    includes = []
    for line in lines[1:]:
        match = re.fullmatch(r'#include "([^"\\]+)"', line)
        require(match is not None, "probe must be includes only")
        includes.append(match.group(1))
    require(len(includes) == len(set(includes)), "duplicate probe header")
    require(includes == expected, "header inventory/order")
    for module, actual in components.items():
        deps = dependencies[module]
        require(all(dep in components for dep in deps), "missing policy dependency")
        registration = 'idf_component_register(INCLUDE_DIRS "include"'
        if deps:
            registration += " REQUIRES " + " ".join(deps)
        require(actual.strip() == registration + ")", "component registration: " + module)
    registration = ('idf_component_register(SRCS "qualification_main.cpp" "qualification_core.cpp"\n'
                    '    PRIV_REQUIRES ' + " ".join(sorted(components)) +
                    ' log esp_driver_rmt esp_driver_i2s\n    REQUIRED_IDF_TARGETS esp32)')
    require(main_cmake.startswith(registration + "\n"), "native main registration")
    require(entry.splitlines().count(MAIN_INCLUDE) == 1, "probe entry inclusion")
    require(entry.splitlines().count(SDK_INCLUDE) == 1, "SDK declaration probe entry inclusion")
    require(entry.splitlines().count(ABI_INCLUDE) == 1, "SDK ABI probe entry inclusion")
    require(main_cmake.splitlines().count(TRACE_FLAGS) == 1, "native trace compile flags")


def main():
    main_dir = ROOT / "firmware/main"
    component_root = ROOT / "firmware/components"
    require((main_dir / SDK_PROBE).is_file(), "missing SDK declaration probe")
    require((main_dir / ABI_PROBE).is_file(), "missing SDK ABI probe")
    public = sorted(p for p in component_root.glob("*/include/**/*.hpp") if p.is_file())
    private = sorted(p for p in main_dir.glob("*.hpp") if p.name != PROBE)
    require(public and private, "empty inventory")
    expected = []
    modules = set()
    for p in public:
        parts = p.relative_to(component_root).parts
        modules.add(parts[0])
        expected.append(Path(*parts[2:]).as_posix())
    expected.extend(p.name for p in private)
    dependencies = json.loads((ROOT / "docs/architecture/dependency-policy.json").read_text())["dependencies"]
    components = {module: (component_root / module / "CMakeLists.txt").read_text()
                  for module in sorted(modules)}
    probe = (main_dir / PROBE).read_text()
    main_cmake = (main_dir / "CMakeLists.txt").read_text()
    entry = (main_dir / "qualification_main.cpp").read_text()
    check(probe, components, main_cmake, entry, expected, dependencies)
    print(f"native header manifest: {len(modules)} modules, {len(public)} public + "
          f"{len(private)} app-private headers PASS (static inventory only)")

    first = '#include "' + expected[0] + '"'
    module = sorted(modules)[0]
    broken = dict(components)
    broken[module] = 'idf_component_register(INCLUDE_DIRS "include")'
    cases = [
        (probe.replace(first, "", 1), components, main_cmake, entry, "header inventory/order"),
        (probe + first + "\n", components, main_cmake, entry, "duplicate probe header"),
        (probe.replace(first, '#include "unknown.hpp"', 1), components, main_cmake, entry, "header inventory/order"),
        (probe + "int not_a_probe;\n", components, main_cmake, entry, "probe must be includes only"),
        (probe, broken, main_cmake, entry, "component registration: " + module),
        (probe, components, main_cmake.replace(" " + module + " ", " ", 1), entry, "native main registration"),
        (probe, components, main_cmake.replace("REQUIRED_IDF_TARGETS esp32)", "REQUIRED_IDF_TARGETS esp32 esp32c3)"),
         entry, "native main registration"),
        (probe, components, main_cmake, entry.replace(MAIN_INCLUDE, "", 1), "probe entry inclusion"),
        (probe, components, main_cmake, entry.replace(SDK_INCLUDE, "", 1), "SDK declaration probe entry inclusion"),
        (probe, components, main_cmake, entry.replace(ABI_INCLUDE, "", 1), "SDK ABI probe entry inclusion"),
        (probe, components, main_cmake.replace(" -H)", ")", 1), entry, "native trace compile flags"),
        (probe, components, main_cmake.replace(" esp_driver_i2s", "", 1), entry, "native main registration"),
    ]
    for pr, co, cm, en, reason in cases:
        try:
            check(pr, co, cm, en, expected, dependencies)
        except Rejected as exc:
            require(str(exc) == reason, f"unexpected rejection: {exc}")
        else:
            raise AssertionError(f"negative fixture accepted: {reason}")
    print(f"{len(cases)}/{len(cases)} exact static manifest negative fixtures rejected")


if __name__ == "__main__":
    main()
