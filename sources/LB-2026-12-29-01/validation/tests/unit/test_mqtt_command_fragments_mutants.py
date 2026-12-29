"""Exact assertion probes for shared light/preset assembly, using actual catalog owners."""
import argparse
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument('--root', type=Path, required=True)
p.add_argument('--compiler', required=True)
a = p.parse_args()
app = a.root.resolve() / 'firmware/main'
components = app.parent / 'components'
header = 'mqtt_light_fragments.hpp'
mutants = (
    ('push floor handoff', 'const auto receipt=push_live(session,topic,retained,total,offset,bytes,arrival);\n        publish_clock_floor();', 'const auto receipt=push_live(session,topic,retained,total,offset,bytes,arrival);'),
    ('service floor handoff', 'const auto status=service_live();\n        publish_clock_floor();', 'const auto status=service_live();'),
    ('role continuity', 'if (pending() && role!=role_) return reject(Status::conflict);', '(void)role;'),
    ('preset total cap', 'if (role==Role::preset_set && total>17) return reject(Status::invalid);', '(void)total;'),
    ('service role', 'const auto topic=ingress_.topics_.topic(role_);\n        if (!topic.ok()) return reject(topic.status()).status;\n        auto observed=ingress_.fragment_stamp(ingress_.peer_.session,topic.get()->view(),false,role_);', 'const auto topic=ingress_.topics_.topic(Role::light_set);\n        if (!topic.ok()) return reject(topic.status()).status;\n        auto observed=ingress_.fragment_stamp(ingress_.peer_.session,topic.get()->view(),false,Role::light_set);'),
    ('final preset scope', 'stamp_,authorize);', 'stamp_,[&]() noexcept {(void)authorize;return Status::ok;});'),
    ('catalog clock fault', 'if (preset_.clock_faulted()) ingress_.clock_fault_=true;', '(void)preset_.clock_faulted();'),
    ('transport floor', '                preset_.advance_clock_floor(ingress_.last_);\n                const auto authorize=', '                const auto authorize='),
    ('catalog high-water', 'if (observed>ingress_.last_) ingress_.last_=observed;', '(void)observed;'),
)
source = (app / header).read_text()
for label, old, new in mutants:
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        for name in (header, 'mqtt_command_fragments.hpp'):
            (tmp / name).write_text((app / name).read_text())
        (tmp / header).write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        includes = [tmp, app] + [components / f'{c}/include' for c in ('network','contracts','control','effects','domain','resources','storage')]
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', *[arg for path in includes for arg in ('-I', str(path))], str(app / 'tests/mqtt_catalog_startup_test.cpp'), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
