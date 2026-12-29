"""Compile isolated weakened owner compositions and require exact test failures."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
original = (root / 'firmware/main/output_owner.hpp').read_text()
mutants = [
    ('unbounded service', 'i<Budget', 'i<Capacity', 4),
    ('arm generation', 'if (a.resource_generation!=generation_) return Status::conflict;', '', 10),
    ('notice as completion', 'if (driver_.verify_completion(n,Status::ok)!=Status::ok)', 'if (false)', 8),
    ('no timeout check', 'coordinator_.check_timeout(now_)', 'Status::busy', 23),
    ('no loss veto', 'if (inbox_.lost() || !generation_', 'if (!generation_', 33),
    ('no generation veto', 'port_.resource_generation()!=generation_ || !port_.resources_ready()', '!port_.resources_ready()', 39),
    ('no size check', 'reserved_<storage_bytes() ||', 'false ||', 42),
    ('ignore start veto', 'driver_.start(t,c,!inbox_.lost() && port_.resource_generation()==generation_)', 'driver_.start(t,c)', 48),
    ('detach request as proof', 'return port_.verify_detached(idle_token_.epoch)==Status::ok?Status::ok:Status::busy;', 'return Status::ok;', 34),
]
for name, old, new, expected in mutants:
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as directory:
        tmp = pathlib.Path(directory)
        (tmp / 'output_owner.hpp').write_text(original.replace(old, new, 1))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti',
                        '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror',
                        '-I', str(tmp), *[arg for module in ('contracts','platform','render') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))],
                        str(root / 'firmware/main/tests/output_owner_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=10)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}')
