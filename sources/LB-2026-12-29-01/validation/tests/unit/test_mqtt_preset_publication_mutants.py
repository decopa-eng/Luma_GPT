"""Exact assertion-exit checks of the app bridge, using interface fixtures."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
args = parser.parse_args()
root = args.root.resolve()
original = (root / 'firmware/main/mqtt_preset_publication.hpp').read_text()
test = root / 'firmware/main/tests/mqtt_preset_publication_test.cpp'
mutants = (
    ('inactive lane', '        if (!lane_.active()) return Status::conflict;\n', '', 0),
    ('version comparison', 'view.version==v?Status::ok:Status::conflict', '(void(v),Status::ok)', 0),
    ('payload comparison', 'return payload==token;', 'return (void(payload),void(token),true);', 0),
    ('pre-read permission', '        if (!permitted()) return Status::unauthorized;\n', '', 0),
    ('post-read permission', '        if (!permitted()) return Status::unauthorized;\n', '', 1),
    ('post-read clock', 'if (!clock(after_time)) return Status::conflict;', '(void)after_time;', 0),
    ('post-read deadline', 'if (after_time>=request_.expires_us) return Status::timeout;', '(void)after_time;', 0),
    ('OFF fence during read', 'after->stamp.off_fence!=before->stamp.off_fence || ', '', 0),
    ('association after read', 'if ((s.selected==0 && !selected.empty()) || (s.selected!=0 && (selected.empty() || selected.id!=s.selected ||\n            selected.catalog_epoch!=s.catalog.epoch || selected.generation!=s.catalog.generation)) ||\n            !root_.selection_report_ready(request_.runtime_epoch)) return Status::conflict;', 'if ((void(selected),!root_.selection_report_ready(request_.runtime_epoch))) return Status::conflict;', 0),
    ('cold clock lane fence', '        if (clock_fault_) lane_.disconnect();\n', '', 0),
)
for name, old, new, occurrence in mutants:
    positions = [i for i in range(len(original)) if original.startswith(old, i)]
    assert len(positions) > occurrence, name
    pos = positions[occurrence]
    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td)
        (tmp / 'mqtt_preset_publication.hpp').write_text(original[:pos] + new + original[pos+len(old):])
        exe = tmp / 'probe'
        subprocess.run([args.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fno-exceptions', '-fno-rtti', '-I', str(tmp), '-I', str(root/'firmware/components/network/include'), '-I', str(root/'firmware/components/contracts/include'), str(test), '-o', str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        if run.returncode != 2 or 'check ' not in run.stderr:
            raise SystemExit(f'{name}: expected assertion exit 2, got {run.returncode}: {run.stderr}')
        print(f'{name}: {run.stderr.strip()} (exit 2)')
print(f'{len(mutants)} exact assertion detections')
