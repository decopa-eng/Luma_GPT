"""Exact assertion exits for registry-driven light discovery and typed startup."""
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
network = components / 'network/include'
header = 'luma/network/mqtt_light_discovery.hpp'
wire = 'basic_effect_wire.hpp'
startup = 'mqtt_initial_publication.hpp'
test = app / 'tests/mqtt_initial_publication_test.cpp'
mutants = (
    ('empty catalog', network, header, 'if (!count || count>128)', 'if (count>128)'),
    ('catalog capacity', network, header, 'if (!count || count>128)', 'if (!count)'),
    ('safe token', network, header, 'if (!token(name))', 'if (name.empty())'),
    ('unique names', network, header, 'if (name==names.name(j))', 'if (false)'),
    ('exact command role', network, header, 'field(TopicRole::light_set,false)', 'field(TopicRole::preset_set,false)'),
    ('no transition', network, header, '"transition":false', '"transition":true'),
    ('exact fit', network, header, 'part.size()>scratch.size()-used', 'part.size()>=scratch.size()-used'),
    ('trailing bytes', network, header, 'status==Status::ok && used==payload.size()', 'status==Status::ok'),
    ('exact reverse lookup', app, wire, 'entry.descriptor.id==token', 'entry.descriptor.id.starts_with(token)'),
    ('exact forward lookup', app, wire, 'if (entry.selection==id)', 'if ((void(id),true))'),
    ('typed discovery bytes', app, startup, 'stage_bytes(Kind::light_config,{scratch.data(),*encoded.get()},*v)', 'stage_bytes(Kind::light_config,"fixture",*v)'),
    ('readiness not synthetic', app, startup, 'return startup_.lane().commands_ready(startup_.gate().session());', 'return true;'),
    ('shared request copy', app, 'mqtt_preset_publication.hpp', 'std::conditional_t<SharedRequest,const Request&,const Request>', 'const Request'),
)
for label, base, path, old, new in mutants:
    source = (base / path).read_text()
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        # Quoted includes resolve relative to the including header first.
        # Copy the including headers so app-local mutants are actually used.
        for name in (startup, wire, "mqtt_preset_publication.hpp"):
            (tmp / name).write_text((app / name).read_text())
        dest = tmp / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        includes = [tmp, app] + [components / f'{c}/include' for c in ('network', 'contracts', 'control', 'effects', 'domain')]
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', *[arg for path in includes for arg in ('-I', str(path))], str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
