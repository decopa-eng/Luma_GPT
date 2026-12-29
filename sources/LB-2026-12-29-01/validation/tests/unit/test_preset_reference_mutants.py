#!/usr/bin/env python3
"""Isolated selection provenance faults: compile and require exact assertion exit."""
import argparse
import concurrent.futures
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--root', type=Path, required=True)
    parser.add_argument('--compiler', required=True)
    args = parser.parse_args()
    root = args.root.resolve()
    app = root / 'firmware/main'
    owner = 'owner_command_admission.hpp'
    scoped = 'scoped_request_admission.hpp'
    cases = [
        ('drop-owned-reference', owner, 'preset_id(c.preset.id)', 'preset_id{}', 1),
        ('drop-owned-epoch', owner, 'catalog_epoch(c.preset.catalog_epoch)', 'catalog_epoch{}', 1),
        ('drop-owned-generation', owner, 'catalog_generation(c.preset.generation)', 'catalog_generation{}', 1),
        ('missing-epoch', owner, 'return c.preset.catalog_epoch && c.preset.generation', 'return c.preset.generation', 2),
        ('missing-generation', owner, ' && c.preset.generation && c.preset.id', ' && c.preset.id', 3),
        ('missing-id', owner, ' && c.preset.id &&', ' &&', 4),
        ('terminal-id', owner, 'c.preset.id!=std::numeric_limits<std::uint32_t>::max() && ', '', 5),
        ('power-in-tag', owner, '!c.patch.power && ', '', 6),
        ('zero-brightness', owner, ' && *c.patch.brightness!=0', '', 8),
        ('missing-color', owner, ' && c.patch.color && c.patch.effect;', ' && c.patch.effect;', 9),
        ('missing-effect', owner, ' && c.patch.effect;', ';', 10),
        ('skip-scoped-shape', scoped, 'if (!valid_preset_reference(c)) return {Status::invalid};', '', 2),
        ('skip-scoped-policy', scoped, 'if (!permits_preset_reference<Commit>(auth_,c)) return {Status::unauthorized};', '', 20),
        ('skip-direct-shape', owner, 'if (!valid_preset_reference(c)) return Status::invalid;', '', 30),
        ('skip-direct-policy', owner, 'if (!permits_preset_reference<Commit>(auth_,c)) return Status::unauthorized;', '', 31),
        ('skip-dispatch-policy', owner, 'if (!permits_preset_reference<Commit>(auth_,entry.command)) return Status::unauthorized;', '', 21),
        ('replay-ignore-tag', scoped, 'if (old.preset!=c.preset) return {Status::conflict};', '', 15),
        ('unsupported-policy-allow', owner, 'return false;\n}\n\n// Independently owned', 'return true;\n}\n\n// Independently owned', 35),
        ('unsupported-commit-allow', owner, 'requires { Commit::supports_preset_reference; auth.permits_preset(c); }', 'requires { auth.permits_preset(c); }', 40),
    ]
    # The last probe removes both parts of the commit opt-in, preserving a
    # compilable mutant even when the commit implementation has no flag.
    def run(case):
        name, header, old, new, expected = case
        original = (app / header).read_text()
        if original.count(old) != 1:
            raise RuntimeError(f'{name}: mutation anchor not unique')
        changed = original.replace(old, new)
        if name == 'unsupported-commit-allow':
            changed = changed.replace('if constexpr (Commit::supports_preset_reference) return auth.permits_preset(c);', 'return auth.permits_preset(c);')
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            for path in app.glob('*.hpp'):
                (work / path.name).write_bytes(path.read_bytes())
            (work / header).write_text(changed)
            exe = work / 'probe'
            cmd = [args.compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti',
                   '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror',
                   '-I', str(work), '-I', str(app)]
            for component in ('contracts', 'control', 'resources'):
                cmd.extend(['-I', str(root / 'firmware/components' / component / 'include')])
            cmd.extend([str(app / 'tests/preset_reference_test.cpp'), '-o', str(exe)])
            subprocess.run(cmd, check=True, timeout=60)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
            if result.returncode != expected or result.stderr != f'assertion {expected}\n':
                raise RuntimeError(f'{name}: {result.returncode} {result.stderr!r}, expected {expected}')
            return f'{name}: rejected at {expected}'

    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for result in pool.map(run, cases):
            print(result, flush=True)
    print(f'{len(cases)}/{len(cases)} exact assertion exits')


if __name__ == '__main__':
    main()
