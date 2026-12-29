"""Compile isolated weakened runtime barriers and demand exact failures."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
app = root / 'firmware/main'
original = (app / 'runtime_scheduler.hpp').read_text()
mutants = [
    ('credit overflow', 'contracts::checked_add(bytes,static_cast<std::uint32_t>(sizeof(Objects)),bytes)', '(bytes+=static_cast<std::uint32_t>(sizeof(Objects)),true)', 4),
    ('credit minimum', 'port_.attach(mask,*c.get())', 'port_.attach(mask,resources::ResourceCredits{1,1})', 37),
    ('maintenance permission', 'if (!authorized) return Status::unauthorized;', 'if (!authorized) {}', 6),
    ('cutoff before release', 'detached_ && safety_.verify_cutoff(epoch_)==Status::ok', 'detached_', 16),
    ('cutoff proof', 'return safety_.verify_cutoff(epoch_)==Status::ok && safety_.verify_audio_stopped(epoch_)==Status::ok', 'return safety_.verify_audio_stopped(epoch_)==Status::ok', 20),
    ('audio proof', 'safety_.verify_audio_stopped(epoch_)==Status::ok &&', '', 63),
    ('global quiescence', 'safety_.verify_quiescent(epoch_)==Status::ok;', 'true;', 19),
    ('deadline equality', 'last_>=deadline_', 'last_>deadline_', 25),
    ('watchdog refreshed by normal calls', 'n-last_service_>gap_', 'n-last_>gap_', 55),
    ('ignore protection signal', 'if (protection_.load(std::memory_order_acquire)==0)', 'if (true)', 51),
    ('ignore retirement proof', 'if (!clock(false) || !proofs() || !clock(false) || observe_protection()) { protect(); return Status::driver_fault; }', 'if (!clock(false) || observe_protection()) { protect(); return Status::driver_fault; }', 58),
]
for name, old, new, expected in mutants:
    assert old in original, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        weakened = original.replace(old, new)
        if name == 'ignore retirement proof':
            # Retirement now has an additional independent post-finish proof.
            # Remove both checks within retire to test absence of the guard.
            anchor = 'if (!clock(false) || last_>=deadline_ || !proofs() || observe_protection())'
            assert anchor in weakened
            before, after = weakened.split('    [[nodiscard]] Status retire() noexcept {', 1)
            weakened = before + '    [[nodiscard]] Status retire() noexcept {' + after.replace(anchor, 'if (!clock(false) || last_>=deadline_ || observe_protection())', 1)
        (tmp / 'runtime_scheduler.hpp').write_text(weakened)
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','render','resources') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests/runtime_scheduler_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
