"""Exact assertion-exit probes of checked preset ingress and real catalog access."""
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
ingress = 'mqtt_preset_ingress.hpp'
access = 'preset_catalog_access.hpp'
test = app / 'tests/mqtt_preset_ingress_test.cpp'
mutants = (
    ('canonical padding', access, ' || canonical.get()->view()!=token', ''),
    ('pre-read arrival stamp', access, 'if (auto s=fresh();s!=Status::ok) return {s};', '(void)fresh;'),
    ('arrival OFF fence', access, 'expected.epoch,expected.off_fence,expected.revision', 'expected.epoch,live->stamp.off_fence,expected.revision'),
    ('arrival revision', access, 'expected.epoch,expected.off_fence,expected.revision', 'expected.epoch,expected.off_fence,{}'),
    ('final live authority', access, 'if (auto s=authorize();s!=Status::ok) return s;', '(void)authorize;'),
    ('post-IO stamp', access, 'return fresh();', 'return Status::ok;'),
    ('tagged select final check', access, 'if (auto s=final_gate();s!=Status::ok) return {s};\n            return submit_reference', '(void)final_gate;\n            return submit_reference'),
    ('Manual final check', access, 'if (auto s=final_gate();s!=Status::ok) return {s};\n        return submit_reference', '(void)final_gate;\n        return submit_reference'),
    ('captured queued revision', access, 'select(root,request,expected.revision,0,final_gate)', 'select(root,request,{},0,final_gate)'),
    ('preset role only', ingress, 'if (*role.get()!=network::TopicRole::preset_set) return Status::unsupported;', '(void)role;'),
    ('last scope', ingress, ' || !gate_.permits_ingress(session,network::TopicRole::preset_set,topic)', ''),
    ('last deadline', ingress, 'return time();', 'return Status::ok;'),
    ('sticky rollback', ingress, 'clock_fault_ || now<last_', 'now<last_'),
    ('local disconnect', ingress, 'if (closed_) return Status::conflict;', '(void)closed_;'),
)
for label, name, old, new in mutants:
    source = (app / name).read_text()
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        for filename in (access, ingress):
            (tmp / filename).write_text((app / filename).read_text())
        (tmp / name).write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        includes = [tmp, app] + [components / f'{c}/include' for c in ('network','contracts','control','resources','storage')]
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', *[arg for path in includes for arg in ('-I', str(path))], str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
