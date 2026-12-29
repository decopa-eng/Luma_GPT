#!/usr/bin/env python3
"""Require exact assertion exits from targeted checkpoint safety mutants."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=Path, required=True)
parser.add_argument('--compiler', required=True)
args = parser.parse_args()
root = args.root.resolve()
base = root / 'firmware/components/storage/include'
checkpoint = 'luma/storage/history_checkpoint.hpp'
port = 'luma/storage/preset_history_port.hpp'
test = root / 'tests/unit/history_checkpoint_test.cpp'
cases = [
    (checkpoint, 'rotation-pre-authority', 'if(auto st=authorize();st!=Status::ok) return st;\n        if(auto st=fresh();st!=Status::ok) return st;\n        if(auto st=exact(w.prior_);st!=Status::ok) return st;',
     'if(auto st=authorize();false && st!=Status::ok) return st;\n        if(auto st=fresh();st!=Status::ok) return st;\n        if(auto st=exact(w.prior_);st!=Status::ok) return st;', 'rotation authority veto'),
    (checkpoint, 'rotation-final-authority', 'if(auto st=authorize();st!=Status::ok) return st;\n        if(auto st=fresh();st!=Status::ok) return st;\n        if(auto st=exact(w.staged_);st!=Status::ok) return st;',
     'if(auto st=authorize();false && st!=Status::ok) return st;\n        if(auto st=fresh();st!=Status::ok) return st;\n        if(auto st=exact(w.staged_);st!=Status::ok) return st;', 'CHECK(rotate(previous,new_scope,new_origin)==Status::unauthorized);'),
    (checkpoint, 'rotation-final-readback', 'if(auto st=exact(w.staged_);st!=Status::ok) return st;\n        return d.left()?Status::ok:Status::timeout;',
     'if(auto st=exact(w.staged_);false && st!=Status::ok) return st;\n        return d.left()?Status::ok:Status::timeout;', 'final rotation readback'),
    (port, 'unsealed-write', 's!=Status::ok) return s;\n        }\n        if (p.data_slot!=H::none)',
     'false && s!=Status::ok) return s;\n        }\n        if (p.data_slot!=H::none)', 'unsealed edge veto'),
    (checkpoint, 'exact-plan', 'if(auto s=port.verify_committed_successor(who,tip.floor,w.previous_,expected.floor,w.current_,action);s!=Status::ok) return s;',
     'if(auto s=port.verify_committed_successor(who,tip.floor,w.previous_,expected.floor,w.current_,action);false && s!=Status::ok) return s;', 'wrong actual planner action'),
    (checkpoint, 'fresh-permit', 'if(auto s=b.authorize_checkpoint(&next,next,action,left);s!=Status::ok) return s;',
     'if(auto s=b.authorize_checkpoint(&next,next,action,left);false && s!=Status::ok) return s;', 'CHECK(seal(port,reboot,fresh,two,H::Action::save,true)==Status::unauthorized)'),
    (checkpoint, 'retained-identity', 'if(already && next.tip_state!=old.get()->tip_state) return Status::conflict;', '', 'retained identity veto'),
]
lines = test.read_text().splitlines()


def run(case):
    path, name, old, new, marker = case
    source = (base / path).read_text()
    hits = [i for i, line in enumerate(lines, 1) if marker in line]
    if source.count(old) != 1 or len(hits) != 1:
        raise RuntimeError(f'{name}: nonunique source/test anchor {hits}')
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        changed = work / path
        changed.parent.mkdir(parents=True)
        changed.write_text(source.replace(old, new))
        exe = work / 'probe'
        cmd = [args.compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti',
               '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pedantic', '-I', str(work)]
        for component in ('contracts', 'storage', 'lifecycle'):
            cmd += ['-I', str(root / 'firmware/components' / component / 'include')]
        subprocess.run(cmd + [str(test), '-lcrypto', '-o', str(exe)], check=True, timeout=120)
        result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120)
        if result.returncode != 1 or not result.stderr.startswith(f'line {hits[0]}: '):
            raise RuntimeError(f'{name}: exit={result.returncode}, stderr={result.stderr!r}, expected line {hits[0]}')
        return f'{name}: exact assertion line {hits[0]}'


with ThreadPoolExecutor(max_workers=2) as pool:
    for result in pool.map(run, cases):
        print(result, flush=True)
print(f'{len(cases)}/{len(cases)} exact runtime detections')
