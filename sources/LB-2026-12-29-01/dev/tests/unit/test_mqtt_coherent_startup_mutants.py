"""Exact assertion exit probes of coherent startup observation and light wire."""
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
header = 'mqtt_coherent_startup.hpp'
source = (app / header).read_text()
test = app / 'tests/mqtt_coherent_startup_test.cpp'
mutants = (
    ('one shot binding', 'if (expected_) return Status::busy;', '(void)expected_;'),
    ('exact catalog options', 'current.count!=expected_->count || current.ids!=expected_->ids', 'false'),
    ('same applied report', '!contracts::same_report(current.light,expected_->light)', 'false'),
    ('intra-observation coherence', '!contracts::same_report(*before.get(),*after.get())', 'false'),
    ('exact selection identity', '(s.selected==0 ? !selected.empty() : (selected.empty() || selected.id!=s.selected ||\n                selected.catalog_epoch!=s.catalog.epoch || selected.generation!=s.catalog.generation))', '(void(selected),false)'),
    ('exact topic', 'expected.get()->view()==topic && verified(session,topics_) &&\n            gate_.permits_publish', 'verified(session,topics_) &&\n            gate_.permits_publish'),
    ('exact principal', 'r.peer.principal!=request_.peer.principal || ', ''),
    ('all startup scopes', 'if (!all_scopes()) return R::failure(Status::unauthorized);', 'if (!permits_publish(request_,Kind::light_state)) return R::failure(Status::unauthorized);'),
    ('post-observation deadline', 'if (auto status=time();status!=Status::ok) return R::failure(status);', '(void)last_;'),
    ('sorted catalog', '(i && id<=out.ids[i-1])', 'false'),
    ('selected membership', 'if (!found) return R::failure(Status::conflict);', '(void)found;'),
    ('exact light payload', 'network::MqttLightState::matches(*report,resolve_,view.payload)', 'true'),
)
for label, old, new in mutants:
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        (tmp / header).write_text(source.replace(old, new, 1))
        exe = tmp / 'probe'
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', '-I', str(tmp), '-I', str(app), '-I', str(network), '-I', str(contracts), '-I', str(control), str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
