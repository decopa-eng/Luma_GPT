"""Actual Root state-only refresh probes; no native transport evidence."""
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
    ('unchanged snapshot no-op', 'mqtt_coherent_startup.hpp',
     'if (next.selected==expected_->selected && contracts::same_report(next.light,expected_->light))',
     'if (false)', 393),
    ('state refresh terminal phase', 'luma/network/mqtt_bootstrap.hpp',
     'if (phase_==Phase::preset_state && state_only_) {phase_=Phase::ready;state_only_=false;return;}',
     '(void)state_only_;', 413),
    ('resume remains suspended', 'mqtt_startup_commands.hpp',
     'if (s==Status::ok) refreshing_=phase()!=Phase::ready;',
     'if (s==Status::ok) refreshing_=false;', 414),
    ('refresh drops pending commands', 'mqtt_startup_commands.hpp',
     'if (auto s=fragments_.discard_through(arrival_floor);s!=Status::ok) {disconnect();return s;}\n        const auto s=fence(startup_.refresh_states());',
     '(void)arrival_floor;\n        const auto s=fence(startup_.refresh_states());', 403),
)
selected = mutants if args.case is None else (mutants[args.case],)
for label, header, old, new, expected in selected:
    source = ((components / 'network/include' if '/' in header else app) / header).read_text()
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory(prefix='luma-refresh-root-mutant-') as temp:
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
