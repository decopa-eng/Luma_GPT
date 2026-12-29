"""Exact assertion-exit probes for bounded fragmented light command delivery."""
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
header = 'mqtt_light_fragments.hpp'
ingress = 'mqtt_light_ingress.hpp'
test = app / 'tests/mqtt_light_fragments_test.cpp'
mutants = (
    ('session identity', header, 'if (!session || session!=ingress_.peer_.session) return {Status::unauthorized};', 'if (!session) return {Status::unauthorized};'),
    ('old ordinal', header, 'if (closed_ || !ordinal || ordinal<ordinal_) return {Status::conflict};', 'if (closed_ || !ordinal) return {Status::conflict};'),
    ('no completed replay', header, 'else if (!pending()) return {Status::conflict};', 'else if (false) return {Status::conflict};'),
    ('no interleaving', header, 'if (pending() || offset) return reject(Status::conflict);', 'if (pending()) clear();\n            if (offset) return reject(Status::conflict);'),
    ('capacity', header, 'total>Capacity || ', ''),
    ('exact total', header, 'total!=total_ || ', ''),
    ('contiguous offset', header, ' || offset!=used_', ''),
    ('first stamp across callbacks', ingress, 'if (!after || contracts::check_expectation(after->stamp,{before->stamp.epoch,before->stamp.off_fence,before->stamp.revision})!=Status::ok)', 'if (!after)'),
    ('continuation stamp', header, 'else if (!same(*observed.get()))', 'else if (false)'),
    ('final expected stamp', ingress, 'if (expected && contracts::check_expectation(intent->stamp,{expected->epoch,expected->off_fence,expected->revision})!=Status::ok)', 'if ((void(expected),false))'),
    ('service stamp', header, 'if (!same(*observed.get())) return reject(Status::conflict).status;', '(void)observed;'),
    ('disconnect', header, 'clear();closed_=true;', 'clear();'),
    ('fragment exact topic', ingress, 'topic!=exact.get()->view() || ', ''),
    ('fragment retained', ingress, 'if (retained) return R::failure(Status::invalid);', '(void)retained;'),
)
for label, name, old, new in mutants:
    source = (app / name).read_text()
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        # Quoted include in the fragment owner must resolve the mutated copy.
        for filename in (header, ingress):
            (tmp / filename).write_text((app / filename).read_text())
        (tmp / name).write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        includes = [tmp, app] + [components / f'{c}/include' for c in ('network','contracts','control','effects','domain','resources')]
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', *[arg for path in includes for arg in ('-I', str(path))], str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
