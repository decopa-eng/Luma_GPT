"""Exact assertion exits for the shorter outgoing publication lease, host only."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import re

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
parser.add_argument('--case', type=int)
args = parser.parse_args()
root = args.root.resolve()
components = root / 'firmware/components'
header = 'luma/network/mqtt_bootstrap.hpp'
source = (components / 'network/include' / header).read_text()
test = root / 'tests/unit/mqtt_bootstrap_test.cpp'
mutants = (
    ('shorten the session deadline',
     'message_ttl_ && message_ttl_<expires-handoff?handoff+message_ttl_:expires', 'expires', 123),
    ('overflow-safe session clamp',
     'message_ttl_ && message_ttl_<expires-handoff?handoff+message_ttl_:expires',
     'message_ttl_?handoff+message_ttl_:expires', 139),
    ('final native-copy deadline',
     'if (view.expires_us!=owner.expires_ && owner.last_>=view.expires_us) return R::failure(Status::timeout);',
     '(void)view;', 135),
    ('post-copy deadline',
     'if (lane_.publication_deadline()!=expires_ && last_>=lane_.publication_deadline()) return fail(Status::timeout);',
     '(void)last_;', 142),
    ('post-ACK deadline',
     'if (message_deadline!=expires_ && last_>=message_deadline) return fail(Status::timeout);',
     '(void)message_deadline;', 144),
)
selected = mutants if args.case is None else (mutants[args.case],)
for label, old, new, expected in selected:
    assert source.count(old) == 1, label
    with tempfile.TemporaryDirectory(prefix='luma-message-deadline-') as temp:
        work = Path(temp)
        dest = work / header
        dest.parent.mkdir(parents=True)
        dest.write_text(source.replace(old, new, 1))
        binary = work / 'probe'
        cmd = [args.compiler, '-std=c++20', '-Os', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion',
               '-Werror', '-fno-exceptions', '-fno-rtti', '-fsanitize=undefined', '-fno-sanitize-recover=all',
               '-I', str(work), '-I', str(components / 'network/include'),
               '-I', str(components / 'contracts/include'), str(test), '-o', str(binary)]
        subprocess.run(cmd, check=True, timeout=60)
        result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=10)
        if result.returncode != 2 or not re.fullmatch(rf'check {expected} line \d+', result.stderr.strip()):
            raise AssertionError(f'{label}: expected check {expected}, got exit {result.returncode}: {result.stderr}')
        print(f'{label}: {result.stderr.strip()} (exit 2)', flush=True)
print(f'{len(selected)} exact assertion detections')
