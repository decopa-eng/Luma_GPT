"""Exact assertion-exit checks of the portable publication lane (not a broker)."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
args = parser.parse_args()
root = args.root.resolve()
header = root / 'firmware/components/network/include/luma/network/mqtt_publication.hpp'
original = header.read_text()
test = root / 'tests/unit/mqtt_publication_test.cpp'
mutants = (
    ('send freshness', 'if (auto s=validate(view());s!=Status::ok) return fail(s);', '(void)validate(view());', 0),
    ('ack freshness', 'if (auto s=validate(view());s!=Status::ok) return fail(s);', '(void)validate(view());', 1),
    ('ticket fence', ' || ticket!=view().ticket', ' || ticket.session!=view().ticket.session', 0),
    ('packet fence', ' || packet!=packet_', ' || (packet==0)', 0),
    ('deadline equality', 'if (now>=expires_) return fail(Status::timeout);', 'if (now>expires_) return fail(Status::timeout);', 0),
    ('session reuse', 'session<=session_', 'session<session_', 0),
    ('sticky clock', 'clock_fault_ || now<last_', 'now<last_', 0),
)
for name, old, new, occurrence in mutants:
    positions = [i for i in range(len(original)) if original.startswith(old, i)]
    assert len(positions) > occurrence, name
    pos = positions[occurrence]
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        dest = tmp / 'luma/network/mqtt_publication.hpp'
        dest.parent.mkdir(parents=True)
        dest.write_text(original[:pos] + new + original[pos+len(old):])
        exe = tmp / 'probe'
        subprocess.run([args.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wpedantic', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', '-I', str(tmp), '-I', str(root/'firmware/components/contracts/include'), str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{name}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{name}: {run.stderr.strip()} (exit 2)')
print(f'{len(mutants)} exact assertion detections')
