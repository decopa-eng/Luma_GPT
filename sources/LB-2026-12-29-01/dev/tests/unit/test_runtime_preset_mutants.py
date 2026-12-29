#!/usr/bin/env python3
"""Exact assertion detections for RuntimeControl tagged scene integration."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
parser.add_argument('--start', type=int, default=0)
parser.add_argument('--end', type=int)
a = parser.parse_args()
root = a.root.resolve()
app = root / 'firmware/main'
runtime = 'runtime_control.hpp'
helper = 'scene_reference_commit.hpp'
cases = [
    (runtime, 'tag-opt-in', 'static constexpr bool supports_preset_reference=PresetReferences;', 'static constexpr bool supports_preset_reference=false;', 116),
    (runtime, 'logical-final-reference', ' || !permits_preset_reference<Commit>(self.auth_,c)', '', 146),
    (runtime, 'before-prepare-reference', 'if (!permits_preset_reference<Commit>(auth_,p.command)) return Status::unauthorized;', '', 136),
    (helper, 'final-runtime-gate', 'return gate(after);', 'return Status::ok;', 144),
    (runtime, 'no-reentrant-step', 'Status step() noexcept {\n        if (scene_transaction_) return Status::busy;', 'Status step() noexcept {', 132),
    (runtime, 'historical-not-live', 'if (!scene || output_.blackout_pending() || port_.now_us()>=expiry) {blackout();return Status::conflict;}', 'if (!scene) {blackout();return Status::ok;}', 156),
]
for file, name, old, new, expected in cases[a.start:a.end]:
    with tempfile.TemporaryDirectory(prefix='luma-runtime-preset-') as tmp:
        overlay = Path(tmp)
        for header in (runtime, helper):
            source = (app / header).read_text()
            if header == file:
                if source.count(old) != 1:
                    raise RuntimeError(f'{name}: nonunique anchor')
                source = source.replace(old, new)
            (overlay / header).write_text(source)
        exe = overlay / 'probe'
        cmd = [a.compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pedantic', '-pthread', '-I', str(overlay), '-I', str(app)]
        for include in sorted((root / 'firmware/components').glob('*/include')):
            cmd += ['-I', str(include)]
        subprocess.run(cmd + [str(app / 'tests/runtime_control_test.cpp'), '-o', str(exe)], check=True, timeout=120)
        result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
        if result.returncode != expected or result.stderr != f'assertion {expected}\n':
            raise RuntimeError(f'{name}: expected {expected}, got {result.returncode}: {result.stderr!r}')
        print(f'{name}: exact assertion {expected}', flush=True)
print(f'{len(cases[a.start:a.end])}/{len(cases[a.start:a.end])} exact runtime detections')
