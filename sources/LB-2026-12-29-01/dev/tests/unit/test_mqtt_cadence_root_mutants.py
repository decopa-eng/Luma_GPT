"""Actual Root cadence probes; no native transport evidence."""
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
    ('explicit opt in', 'mqtt_startup_commands.hpp',
     'if (!refresh_interval_) return Status::invalid;\n        if (cadence_cycle_) {',
     '(void)refresh_interval_;\n        if (cadence_cycle_) {', 433),
    ('cadence cooldown', 'mqtt_startup_commands.hpp',
     'if (polled_ && (*now.get()-last_poll_)<refresh_interval_) return service();',
     '(void)polled_;', 471),
    ('pending fragment preserved', 'mqtt_startup_commands.hpp',
     'if (phase()!=Phase::ready || refreshing_ || fragments_.pending()) return service();',
     'if (phase()!=Phase::ready || refreshing_) return service();', 437),
    ('single in-flight message', 'mqtt_startup_commands.hpp',
     'if (startup_.pending()) return service();', '(void)startup_.pending();', 450),
    ('trusted resume floor', 'mqtt_startup_commands.hpp',
     'if (phase()==Phase::ready) return resume(arrival_floor);', 'if (phase()==Phase::ready) return resume(0);', 461),
    ('failed automatic stage fences', 'mqtt_startup_commands.hpp',
     'if (auto s=stage(scratch);s!=Status::ok) {disconnect();return s;}',
     'if (auto s=stage(scratch);s!=Status::ok) return s;', 447),
    ('resume clears cadence owner', 'mqtt_startup_commands.hpp',
     'refreshing_=false;cadence_cycle_=false;return Status::ok;',
     'refreshing_=false;return Status::ok;', 466),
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
