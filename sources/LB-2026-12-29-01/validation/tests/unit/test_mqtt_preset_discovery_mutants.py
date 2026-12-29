"""Exact assertion-exit probes of discovery bytes and scoped publication."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
args = parser.parse_args()
root = args.root.resolve()
network = root / 'firmware/components/network/include'
app = root / 'firmware/main'
contracts = root / 'firmware/components/contracts/include'
header = 'luma/network/mqtt_preset_discovery.hpp'
bridge = 'mqtt_preset_publication.hpp'
test = app / 'tests/mqtt_preset_publication_test.cpp'
mutants = (
    ('option count', header, 'count>33', 'count>34'),
    ('Manual first', header, 'token!="Manual"', 'token.empty()'),
    ('canonical padding', header, "(token.size()>11 && token[7]=='0')", "(token.size()>17 && token[7]=='0')"),
    ('sorted unique IDs', header, 'id<=previous', 'id<previous'),
    ('selected membership', header, 'if (!selected) return Status::conflict;', '(void)selected;'),
    ('exact capacity', header, 'part.size()>scratch.size()-used', 'part.size()>=scratch.size()-used'),
    ('trailing bytes', header, 'status==Status::ok && used==payload.size()', 'status==Status::ok'),
    ('nonoptimistic', header, '"optimistic":false', '"optimistic":true'),
    ('discovery revalidation', bridge, 'return network::PresetDiscovery::matches(topics_,snapshot,payload);', 'return (void(snapshot),void(payload),true);'),
    ('exact topic scope', bridge, 'return topic.ok() && gate.permits_publish(session,kind,topic.get()->view());', 'return (void(gate),void(session),topic.ok());'),
)
for label, path, old, new in mutants:
    original = ((network if path == header else app) / path).read_text()
    assert original.count(old) == 1, label
    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        dest = tmp / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(original.replace(old, new, 1))
        exe = tmp / 'probe'
        subprocess.run([args.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', '-I', str(tmp), '-I', str(app), '-I', str(network), '-I', str(contracts), str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{label}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{label}: {run.stderr.strip()} (exit 2)', flush=True)
print(f'{len(mutants)} exact assertion detections')
