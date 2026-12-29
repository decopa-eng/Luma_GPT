"""Exact assertion-exit probes for arrival stamp continuity across delivery."""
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
components = root / 'firmware/components'
ingress = 'mqtt_light_ingress.hpp'
fragments = 'mqtt_light_fragments.hpp'
capture = '''        // Capture before the first live readiness/scope callback. Do not
        // reinterpret an old command after an intervening OFF or revision.
        const auto intent=root_.intent();
'''
role = '        if (*role.get()!=network::TopicRole::light_set) return Status::unsupported;\n'
mutants = (
    ('capture after scope', ingress, 'mqtt_light_ingress_test.cpp', capture, '', role, role+capture),
    ('drop complete arrival', ingress, 'mqtt_light_ingress_test.cpp',
     'return submit_impl(session,topic,payload,retained,arrival);', 'return submit_impl(session,topic,payload,retained,(void(arrival),std::nullopt));', '', ''),
    ('drop fragmented arrival', fragments, 'mqtt_light_fragments_test.cpp',
     'if (arrival && contracts::check_expectation(*observed.get(),{arrival->epoch,arrival->off_fence,arrival->revision})!=Status::ok)\n            return reject(Status::conflict);', '(void)arrival;', '', ''),
)
for label, name, test, old, new, old2, new2 in mutants:
    source = (app / name).read_text()
    assert source.count(old) == 1, label
    source = source.replace(old, new, 1)
    if old2:
        assert source.count(old2) == 1, label
        source = source.replace(old2, new2, 1)
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        for header in (ingress, fragments):
            (tmp / header).write_text((app / header).read_text())
        (tmp / name).write_text(source)
        exe = tmp / 'probe'
        includes = [tmp, app] + [components / f'{c}/include' for c in ('network','contracts','control','effects','domain','resources')]
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', *[arg for path in includes for arg in ('-I', str(path))], str(app / 'tests' / test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
