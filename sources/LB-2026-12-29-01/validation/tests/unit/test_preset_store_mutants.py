#!/usr/bin/env python3
"""Compile isolated store mutations and require exact assertion exits."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--root', type=Path, required=True)
    p.add_argument('--compiler', required=True)
    args = p.parse_args()
    root = args.root.resolve()
    inc = root / 'firmware/components/storage/include'
    source = (inc / 'luma/storage/preset_store.hpp').read_text()
    mutations = [
        ('stale-stamp', 'if (expected!=CatalogStamp{epoch_,generation_})', 'if (expected.generation!=generation_)', 7),
        ('ignore-floor', ' || g<floor_', '', 31),
        ('skip-readback', 'if (auto s=port_.matches(this,next,data);s!=Status::ok) return Receipt::failure(s);', '', 22),
        ('no-ambiguity-lock', 'pending_=true;ready_=false;', 'pending_=true;', 15),
        ('ignore-current-crc', ' || contracts::storage_crc32(data)!=current_crc_', '', 55),
        ('ignore-pending-crc', 'crc!=pending_crc_ || ', '', 66),
        ('skip-noop-return', 'if (!changed) {', 'if (!changed && generation_==0) {', 71),
    ]
    for name, old, new, code in mutations:
        if source.count(old) != 1:
            raise RuntimeError(f'{name}: mutation anchor not unique')
        with tempfile.TemporaryDirectory() as tmp:
            temp = Path(tmp)
            header = temp / 'luma/storage/preset_store.hpp'
            header.parent.mkdir(parents=True)
            header.write_text(source.replace(old, new))
            exe = temp / 'mutant'
            cmd = [args.compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti',
                   '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror',
                   '-I', str(temp), '-I', str(inc),
                   '-I', str(root / 'firmware/components/contracts/include'),
                   '-I', str(root / 'simulator/include'),
                   str(root / 'tests/unit/preset_store_test.cpp'), '-o', str(exe)]
            subprocess.run(cmd, check=True, timeout=60)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
            if result.returncode != code or result.stderr != f'assertion {code}\n':
                raise RuntimeError(f'{name}: {result.returncode} {result.stderr!r}, expected {code}')
            print(f'{name}: rejected at {code}')


if __name__ == '__main__':
    main()
