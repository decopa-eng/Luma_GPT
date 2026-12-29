#!/usr/bin/env python3
"""Compile actual targeted mutants; require the intended failing assertion."""
import argparse
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument('--root', type=Path, required=True)
p.add_argument('--compiler', required=True)
a = p.parse_args()
root = a.root.resolve()
rel = Path('luma/lifecycle/retired_ready.hpp')
lifecycle = root / 'firmware/components/lifecycle/include'
contracts = root / 'firmware/components/contracts/include'
original = (lifecycle / rel).read_text()
test = root / 'tests/unit/retired_ready_test.cpp'
mutants = [
    ('marker-only', 'f.media.ticket!=OtaCodec::Ticket::Bytes{}', 'f.media.ticket[OtaCodec::Ticket::marker_offset]!=0', 'b.checks==0 && clean()'),
    ('no-retirement-veto', 'b.verify_retirement(f,left);s!=Status::ok', 'b.verify_retirement(f,left);s==Status::invalid', 'b.checks==2 && clean()'),
    ('no-floor-match', 'f.media.floor!=floor_of(selected) ||', '', 'f.media.floor.next_id--'),
    ('no-hardware-floor', 'm.security_version<f.hardware_security_floor', 'false', '++f.hardware_security_floor'),
    ('no-image-digest', 'v.image!=m.image ||', '', 'b.image.image[0]++'),
    ('epoch-only', '*next.get()!=f', 'next.get()->boot_epoch!=f.boot_epoch', 'b.change_at=phase'),
    ('no-final-read-deadline', 'return remaining()?Status::ok:Status::timeout;', 'return Status::ok;', 'b.late_read_at=phase'),
    ('no-data-veto', 'b.verify_current_data(f,left);s!=Status::ok', 'b.verify_current_data(f,left);s==Status::invalid', 'b.checks==4 && clean()'),
]
lines = test.read_text().splitlines()
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / rel
    path.parent.mkdir(parents=True)
    binary = Path(tmp) / 'probe'
    for name, old, new, marker in mutants:
        assert original.count(old) == 1, name
        matches = [i for i, line in enumerate(lines, 1) if marker in line]
        assert len(matches) == 1, (name, matches)
        path.write_text(original.replace(old, new))
        subprocess.run([a.compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti',
                        '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror',
                        '-I', tmp, '-I', str(lifecycle), '-I', str(contracts), str(test),
                        '-o', str(binary)], check=True, timeout=30)
        r = subprocess.run([str(binary)], capture_output=True, text=True, timeout=10)
        assert r.returncode == 1 and r.stderr.startswith(f'line {matches[0]}: '), (name, r.returncode, r.stderr)
        print(name, 'detected at', matches[0])
