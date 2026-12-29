#!/usr/bin/env python3
"""Require exact runtime assertion failures for storage continuity faults."""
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
port = 'luma/storage/preset_history_port.hpp'
store = 'luma/storage/preset_store.hpp'
test = root / 'tests/unit/preset_history_continuity_test.cpp'
cases = [
    (port, 'fresh-snapshot',
     '        for (auto& record:m.data) record.fill(0);\n        for (auto& record:m.selectors) record.fill(0);', '',
     'media.false_snapshot=true;CHECK(observe(port,b)!=ok)'),
    (port, 'exact-floor', 'if (!F::equal(floor,r.get()->floor)) return Status::conflict;', '',
     'CHECK(observe(port,b)==Status::conflict && media.floor_writes==fw'),
    (store, 'mount-recheck', 'if (auto s=verify(data);s!=Status::ok) return s;',
     'if (auto s=verify(data);false && s!=Status::ok) return s;',
     'CHECK(store.recover_committed_checked(mutate)==Status::conflict'),
    (store, 'mount-permit', 'if (auto s=permit(CatalogStamp{epoch_,g},std::span<const std::uint8_t>(data));s!=Status::ok) return s;',
     'if (auto s=permit(CatalogStamp{epoch_,g},std::span<const std::uint8_t>(data));false && s!=Status::ok) return s;',
     'CHECK(store.recover_committed_checked([](luma::storage::CatalogStamp,std::span<const std::uint8_t>) noexcept {return Status::unauthorized;}'),
    (port, 'mount-exact-state', 'return same(expected,live) && exact_catalog(medium,live.active,bytes)?Status::ok:Status::conflict;',
     'return (static_cast<void>(expected),exact_catalog(medium,live.active,bytes))?Status::ok:Status::conflict;',
     'CHECK(store.recover_committed_checked(mutate)==Status::conflict'),
    (port, 'exact-origin', '!exact_catalog(medium,previous.get()->active,prior)) {',
     '(static_cast<void>(prior),false)) {', 'CHECK(prove(port,wrong,b,H::Action::save)==Status::conflict)'),
    (port, 'exact-selector-plan', 'if (p.selector_slot!=live.selector || !exact_committed<Selector>(medium.selectors[live.selector],p.selector))\n            return Status::conflict;', '',
     'CHECK(prove(port,a,b,H::Action::pin)!=ok)'),
    (port, 'exact-data-plan', 'if (p.data_slot!=H::none && (p.data_slot!=live.active ||\n            !exact_committed<Data>(medium.data[live.active],p.data))) return Status::conflict;', '',
     'CHECK(prove(port,a,b,H::Action::undo)!=ok)'),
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
        subprocess.run(cmd + [str(test), '-o', str(exe)], check=True, timeout=120)
        result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120)
        if result.returncode != 1 or not result.stderr.startswith(f'line {hits[0]}: '):
            raise RuntimeError(f'{name}: exit={result.returncode}, stderr={result.stderr!r}, expected line {hits[0]}')
        return f'{name}: exact assertion line {hits[0]}'


with ThreadPoolExecutor(max_workers=4) as pool:
    for result in pool.map(run, cases):
        print(result, flush=True)
print(f'{len(cases)}/{len(cases)} exact runtime detections')
