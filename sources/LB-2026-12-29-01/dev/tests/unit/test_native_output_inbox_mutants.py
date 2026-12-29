"""Build isolated weakened inboxes and demand exact failing assertions."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
platform = root / 'firmware/components/platform/include'
contracts = root / 'firmware/components/contracts/include'
relative = pathlib.Path('luma/platform/native_output_inbox.hpp')
original = (platform / relative).read_text()
mutants = [
    ('stale token', 'event.token!=active', 'event.token.epoch!=active.epoch', 5),
    ('overflow not sticky', '{ poison(); return Status::resource_limit; }', '{ return Status::resource_limit; }', 11),
    ('poison ignored by consumer', 'if (lost()) return R::failure(Status::resource_limit);', 'if (false) return R::failure(Status::resource_limit);', 12),
    ('zero capacity', 'e.capacity>0 && e.capacity<=MaxChunk', 'e.capacity<=MaxChunk', 13),
    ('oversize capacity', 'e.capacity<=MaxChunk', 'e.capacity<=MaxChunk+1', 13),
    ('notice payload', 'return e.capacity==0;', 'return true;', 13),
    ('unknown kind', 'return false;\n    }\n    void poison', 'return true;\n    }\n    void poison', 13),
]
for name, old, new, expected in mutants:
    assert old in original, name
    with tempfile.TemporaryDirectory() as directory:
        tmp = pathlib.Path(directory)
        header = tmp / relative
        header.parent.mkdir(parents=True)
        # Both loss checks must be disabled for the consumer-loss mutant.
        header.write_text(original.replace(old, new))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pthread', '-I', str(tmp), '-I', str(platform), '-I', str(contracts), str(root / 'tests/unit/native_output_inbox_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}')
