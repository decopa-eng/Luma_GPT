#!/usr/bin/env python3
"""Compile isolated app/store authorization mutations; exact assertion exits."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--root', type=Path, required=True)
    parser.add_argument('--compiler', required=True)
    args = parser.parse_args()
    root = args.root.resolve()
    app = root / 'firmware/main'
    storage = root / 'firmware/components/storage/include'
    contract = root / 'firmware/components/contracts/include'
    control = root / 'firmware/components/control/include'
    resources = root / 'firmware/components/resources/include'
    bridge = 'preset_catalog_access.hpp'
    store = 'luma/storage/preset_store.hpp'
    mutations = [
        ('read-before-auth', bridge,
         'if (auto s=check(request,CatalogAction::select);s!=Status::ok) return {s};\n        const bool native=',
         'const bool native=', 17),
        ('skip-read-reauth', bridge,
         'if (!bytes.ok()) return {bytes.status()};\n        if (auto s=check(request,CatalogAction::select);s!=Status::ok) return {s};',
         'if (!bytes.ok()) return {bytes.status()};', 29),
        ('ignore-live-epoch', bridge, ' || r.runtime_epoch!=gate_.epoch()', '', 30),
        ('ignore-root-epoch', bridge, ' || live->stamp.epoch!=request.runtime_epoch', '', 25),
        ('skip-native-shape', bridge,
         'if (native!=static_cast<bool>(request_id) || (native && !light_revision)) return {Status::invalid};',
         'if (native && request_id==UINT64_MAX) return {Status::invalid};', 22),
        ('mqtt-management', bridge, 'if (!selection && !native) return Status::unauthorized;', '', 7),
        ('ignore-maintenance', bridge, 'if (!selection && !gate_.write_ready(r)) return Status::busy;', '', 6),
        ('ignore-expiry-equality', bridge, 'now>=r.expires_us', 'now>r.expires_us', 10),
        ('skip-clock-fence', bridge, 'clock_fault_ || now<last_', 'clock_fault_', 62),
        ('skip-write-reauth', store,
         'if (auto s=permit();s!=Status::ok) return Receipt::failure(s);\n        pending_crc_=crc;',
         'pending_crc_=crc;', 8),
        ('skip-noop-reauth', store,
         'if (!changed) {\n            if (auto s=permit();s!=Status::ok) return Receipt::failure(s);',
         'if (!changed) {', 13),
    ]
    for name, path, old, new, expected in mutations:
        original = ((app if path == bridge else storage) / path).read_text()
        if original.count(old) != 1:
            raise RuntimeError(f'{name}: mutation anchor not unique')
        with tempfile.TemporaryDirectory() as tmp:
            temp = Path(tmp)
            header = temp / path
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text(original.replace(old, new))
            exe = temp / 'mutant'
            cmd = [args.compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti',
                   '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror',
                   '-I', str(temp), '-I', str(app), '-I', str(contract), '-I', str(storage), '-I', str(control), '-I', str(resources),
                   str(app / 'tests/preset_catalog_access_test.cpp'), '-o', str(exe)]
            subprocess.run(cmd, check=True, timeout=60)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
            if result.returncode != expected or result.stderr != f'assertion {expected}\n':
                raise RuntimeError(f'{name}: {result.returncode} {result.stderr!r}, expected {expected}')
            print(f'{name}: rejected at {expected}', flush=True)


if __name__ == '__main__':
    main()
