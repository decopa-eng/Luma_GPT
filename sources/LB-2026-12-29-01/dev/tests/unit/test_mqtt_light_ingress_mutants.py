"""Exact assertion-exit probes for bounded light command admission."""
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
header = 'mqtt_light_ingress.hpp'
source = (app / header).read_text()
test = app / 'tests/mqtt_light_ingress_test.cpp'
mutants = (
    ('payload cap', 'bytes.empty() || bytes.size()>4096', 'bytes.empty()'),
    ('duplicate keys', 'if (seen&bit) return R::failure(Status::invalid);', 'if ((void(seen),false)) return R::failure(Status::invalid);'),
    ('trailing bytes', "!p.take('}') || !p.end()", "!p.take('}')"),
    ('zero OFF', 'if (out.brightness==0) out.power=contracts::PowerIntent::off;', '(void)out;'),
    ('no implicit ON', 'if (out.brightness==0) out.power=contracts::PowerIntent::off;', 'if (!out.power) {out.power=contracts::PowerIntent::on;} if (out.brightness==0) out.power=contracts::PowerIntent::off;'),
    ('integer range', 'if (v>255) return {};', 'if (false) return {};'),
    ('leading zero', "if (rest_.front()=='0' && rest_.size()>1 && rest_[1]>='0' && rest_[1]<='9') return {};", '(void)rest_;'),
    ('complete RGB', "if (seen!=7 || !take('}')) return {};", "if (!take('}')) return {};"),
    ('same effect identity', 'if (*id.get()==current.id) return E::success(Selection{current});', '(void)current;'),
    ('light role only', 'if (*role.get()!=network::TopicRole::light_set) return Status::unsupported;', '(void)role;'),
    ('last scope', ' || !gate_.permits_ingress(session,network::TopicRole::light_set,topic)', ''),
    ('OFF fence before submit', 'intent->stamp.off_fence,intent->stamp.revision', 'after->stamp.off_fence,intent->stamp.revision'),
    ('last deadline', 'if (auto s=time();s!=Status::ok) return s;\n        const OwnerCommand', 'const OwnerCommand'),
    ('sticky clock rollback', 'clock_fault_ || now<last_', 'now<last_'),
    ('observed revision', 'epoch_,expires_,intent->stamp.revision,*patch.get()', 'epoch_,expires_,{},*patch.get()'),
)
for label, old, new in mutants:
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        (tmp / header).write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        includes = [tmp, app] + [components / f'{c}/include' for c in ('network','contracts','control','effects','domain','resources')]
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', *[arg for path in includes for arg in ('-I', str(path))], str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
