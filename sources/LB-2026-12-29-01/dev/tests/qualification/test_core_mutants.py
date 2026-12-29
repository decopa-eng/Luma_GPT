"""Detect exact runtime assertion failures in the qualification pipeline."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
compiler = sys.argv[1]
app = root / 'firmware/main'
source = (app / 'qualification_core.cpp').read_text()
cases = [
    ('target substituted', 'DeviceCapabilities::reference(target)', '(static_cast<void>(target),DeviceCapabilities::reference(ReferenceTarget::esp32))', 12),
    ('brightness truncated', 'scene.get()->brightness}*257U', 'scene.get()->brightness}*255U', 3),
    ('elapsed ignored', '},elapsed_us);', '},(static_cast<void>(elapsed_us),0));', 3),
    ('total cap loosened', 'total{5000,900000}', 'total{5000,9000000}', 3),
    ('allocation charge proof lost', 'budget.used()==expected && bytes==graph_bytes',
     'budget.used()==Credits{} && bytes==graph_bytes', 13),
    ('second root retry skipped', 'const auto retried=second.start(cfg,model,total);',
     'const auto retried=Status::resource_limit;', 13),
    ('resident size evidence altered', 'graph_bytes,resident.get()->bytes,resident.get()->cycles,',
     'graph_bytes,resident.get()->bytes+1U,resident.get()->cycles,', 14),
]
for name, old, new, expected in cases:
    if source.count(old) != 1:
        raise AssertionError(f'{name}: nonunique anchor')
    with tempfile.TemporaryDirectory(prefix='luma-qualification-mutant-') as tmp:
        p = Path(tmp)
        changed = p / 'qualification_core.cpp'
        changed.write_text(source.replace(old, new))
        exe = p / 'probe'
        cmd = [compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra',
               '-Wconversion', '-Wsign-conversion', '-Werror', '-pedantic', '-I', str(app)]
        for component in ('audio_dsp', 'contracts', 'control', 'domain', 'effects', 'lifecycle', 'network', 'platform', 'render', 'resources', 'storage'):
            cmd += ['-I', str(root / 'firmware/components' / component / 'include')]
        subprocess.run(cmd + [str(changed), str(app / 'tests/qualification_core_test.cpp'), '-o', str(exe)], check=True, timeout=60)
        result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=20)
        if result.returncode != expected or result.stderr.strip() != f'assertion {expected}':
            raise AssertionError(f'{name}: expected {expected}, got {result.returncode}: {result.stderr}')
        print(f'{name}: exact assertion {expected}', flush=True)
print(f'{len(cases)}/{len(cases)} exact runtime detections')
