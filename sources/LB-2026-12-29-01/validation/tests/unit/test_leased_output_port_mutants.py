"""Reject isolated weakened resource and callback lifetime checks."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
resources = root / 'firmware/components/resources/include'
platform = root / 'firmware/components/platform/include'
app = root / 'firmware/main'
lease = 'luma/resources/exclusive_lease.hpp'
fence = 'luma/platform/callback_fence.hpp'
port = 'leased_output_port.hpp'
mutants = [
    (resources, lease, 'overlap', 'if (mask&held_)', 'if (false)', 2),
    (resources, lease, 'credit binding', 'if (e->credits.bytes<minimum.bytes || e->credits.cycles<minimum.cycles)', 'if (false && (e->credits.bytes<minimum.bytes || e->credits.cycles<minimum.cycles))', 6),
    (resources, lease, 'reentrant revoke', 'if (executing_) return Status::busy;\n        if (!find(h))', 'if (!find(h))', 8),
    (resources, lease, 'duplicate binding', ' || e->bound ||', ' ||', 14),
    (resources, lease, 'epoch reuse', ' || epoch<=last_epoch_', '', 47),
    (app, port, 'stop token', 'if (!bound_ || t!=token_ || !stopping_)', 'if (!bound_ || !stopping_)', 22),
    (app, port, 'physical release ignored', 'return backend_.verify_released(epoch_);', 'return Status::ok;', 26),
    (platform, fence, 'overlap not faulted', 'state_.fetch_or(fault,std::memory_order_acq_rel); return Status::driver_fault;', 'return Status::driver_fault;', 40),
    (app, port, 'detach drain ignored', ' || !fence_.drained()', '', 49),
    (app, port, 'old stop blocks new attempt', '(t==token_ && stopping_)', 'stopping_', 53),
    (app, port, 'malformed sequence', 'e.token.sequence?publish(e):Status::invalid', 'publish(e)', 56),
]
for directory, relative, name, old, new, expected in mutants:
    original = (directory / relative).read_text()
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        header = tmp / relative
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(original.replace(old, new, 1))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','render','resources') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests/leased_output_port_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
