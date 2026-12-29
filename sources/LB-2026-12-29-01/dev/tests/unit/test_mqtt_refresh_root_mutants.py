"""Actual Root in-session refresh probes; no native transport evidence."""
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
    ('suspended ingress', 'mqtt_startup_commands.hpp',
     'if (phase()!=Phase::ready || refreshing_) return {Status::unauthorized};\n        if (const auto route=native_receive_.admit_legacy(startup_.session(),session);route!=Status::ok) return {route};\n        const auto r=fragments_.push_at_arrival',
     'if (phase()!=Phase::ready) return {Status::unauthorized};\n        if (const auto route=native_receive_.admit_legacy(startup_.session(),session);route!=Status::ok) return {route};\n        const auto r=fragments_.push_at_arrival', 369),
    ('live resume gate', 'mqtt_startup_commands.hpp',
     'if (!gate_.ready(startup_.session())) {disconnect();return Status::conflict;}',
     '(void)startup_.session();', 370),
    ('resume receive floor', 'mqtt_startup_commands.hpp',
     'if (auto s=fragments_.discard_through(arrival_floor);s!=Status::ok) {disconnect();return s;}\n        refreshing_=false;',
     '(void)arrival_floor;refreshing_=false;', 373),
    ('old ordinal floor', 'mqtt_light_fragments.hpp',
     'if (closed_ || ordinal<ordinal_) return Status::conflict;',
     'if (closed_) return Status::conflict;', 354),
    ('pending discard', 'mqtt_light_fragments.hpp',
     'clear();ordinal_=ordinal;return Status::ok;',
     'ordinal_=ordinal;return Status::ok;', 357),
    ('reuse subscriptions', 'luma/network/mqtt_bootstrap.hpp',
     'if (phase_==Phase::offline && refreshing_) {phase_=Phase::light_config;refreshing_=false;return;}',
     '(void)refreshing_;', 362),
    ('catalog refresh bind fence', 'mqtt_startup_commands.hpp',
     'if (refreshing_ && s!=Status::ok && phase()==Phase::light_config) disconnect();',
     '(void)refreshing_;', 363),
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
