"""Actual Root ACK retirement repair probes; no native transport evidence."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
parser.add_argument('--case', type=int)
args = parser.parse_args()
root = args.root.resolve()
app = root / 'firmware/main'
components = root / 'firmware/components'
mutants = (
    ('require native retirement', 'luma/network/mqtt_bootstrap.hpp',
     'if (!gate_.retired_publication(ticket,packet,topic.get()->view())) return Status::conflict;',
     '(void)gate_.retired_publication(ticket,packet,topic.get()->view());', 552),
    ('share repair budget', 'luma/network/mqtt_bootstrap.hpp',
     'if (!bound_ || !state_only_ || repair_used_ ||',
     'if (!bound_ || !state_only_ || false ||', 551),
    ('wrong ACK has no side effects', 'mqtt_startup_commands.hpp',
     '!startup_.matches_ack(ticket,packet)) return Status::conflict;',
     'false) return Status::conflict;', 539),
    ('obsolete ACK must go offline', 'luma/network/mqtt_bootstrap.hpp',
     'repair_used_=true;state_only_=false;bound_=false;version_={};refreshing_=true;phase_=Phase::offline;\n        return Status::ok;\n    }\n    // Not a native disconnect.',
     'repair_used_=true;state_only_=false;bound_=false;version_={};refreshing_=true;phase_=Phase::ready;\n        return Status::ok;\n    }\n    // Not a native disconnect.', 539),
)
selected = mutants if args.case is None else (mutants[args.case],)
for label, header, old, new, expected in selected:
    source = ((components / 'network/include' if '/' in header else app) / header).read_text()
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory(prefix='luma-cadence-root-mutant-') as temp:
        work = Path(temp)
        for path in app.glob('*.hpp'):
            (work / path.name).write_bytes(path.read_bytes())
        (work / header).parent.mkdir(parents=True, exist_ok=True)
        (work / header).write_text(source.replace(old, new, 1))
        binary = work / 'probe'
        cmd = [args.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion',
               '-Werror', '-fno-exceptions', '-fno-rtti', '-fsanitize=undefined', '-fno-sanitize-recover=all',
               '-pthread', '-DLUMA_MQTT_PRESET_ROOT_TEST=1', '-I', str(work), '-I', str(app)]
        for module in ('contracts', 'resources', 'control', 'platform', 'render', 'audio_dsp', 'domain', 'effects', 'storage', 'network'):
            cmd.extend(['-I', str(components / module / 'include')])
        cmd.extend([str(app / 'tests/runtime_root_test.cpp'), '-o', str(binary)])
        subprocess.run(cmd, check=True, timeout=120)
        result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=15)
        if result.returncode != expected % 256 or result.stderr.strip() != f'assertion {expected}':
            raise AssertionError(f'{label}: expected {expected}, got {result.returncode}: {result.stderr}')
        print(f'{label}: assertion {expected} (exit {result.returncode})', flush=True)
print(f'{len(selected)} exact assertion detections')
