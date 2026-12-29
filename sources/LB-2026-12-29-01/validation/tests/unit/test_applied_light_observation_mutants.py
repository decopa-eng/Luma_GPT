"""Exact assertion exit probes of cold applied projection and JSON bytes."""
import argparse
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument('--root', type=Path, required=True)
p.add_argument('--compiler', required=True)
a = p.parse_args()
root = a.root.resolve()
app = root / 'firmware/main'
network = root / 'firmware/components/network/include'
contracts = root / 'firmware/components/contracts/include'
control = root / 'firmware/components/control/include'
obs = 'applied_light_observation.hpp'
wire = 'luma/network/mqtt_light_state.hpp'
report = 'luma/contracts/applied_light_report.hpp'
test = app / 'tests/applied_light_observation_test.cpp'
mutants = (
    ('OFF blackout', app, obs, 'armed || live || !blackout_complete', 'armed || live || (void(blackout_complete),false)'),
    ('OFF live admission', app, obs, 'armed || live || !blackout_complete', 'armed || !blackout_complete'),
    ('protection', app, obs, 'intent.protection_latched || intent.terminal_fault', 'intent.terminal_fault'),
    ('scene current revision', app, obs, 'intent.stamp,{stamp.epoch,stamp.off_fence,stamp.revision}', 'intent.stamp,{stamp.epoch,stamp.off_fence,{}}'),
    ('live OFF fence', app, obs, 'live->scene.request,{stamp.epoch,stamp.off_fence,stamp.revision}', 'live->scene.request,{stamp.epoch,live->scene.request.off_fence,stamp.revision}'),
    ('live applied revision', app, obs, 'live->scene.applied_revision!=scene->applied_revision ||', ''),
    ('live deadline', app, obs, 'now>=live->expires_us', 'now>live->expires_us'),
    ('brightness cap', app, obs, 'scene->effective_brightness>intent.preferred_brightness ||', ''),
    ('color coherence', app, obs, 'intent.color!=scene->color ||', ''),
    ('report exact projection', contracts, report, '&& a.lit==b.lit', '&& (void(a.lit),void(b.lit),true)'),
    ('token validity', network, wire, 'if (!valid_token(effect))', 'if (effect.empty())'),
    ('exact capacity', network, wire, 'part.size()>scratch.size()-used', 'part.size()>=scratch.size()-used'),
    ('trailing bytes', network, wire, 'status==Status::ok && used==payload.size()', 'status==Status::ok'),
)
for label, base, path, old, new in mutants:
    source = (base / path).read_text()
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        dest = tmp / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', '-I', str(tmp), '-I', str(app), '-I', str(network), '-I', str(contracts), '-I', str(control), str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
