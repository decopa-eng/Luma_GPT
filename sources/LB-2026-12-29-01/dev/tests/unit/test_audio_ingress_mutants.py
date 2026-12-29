"""Reject isolated weakened capture, privacy and admission boundaries."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
app = root / 'firmware/main'
header = 'audio_ingress.hpp'
mutants = [
    (header, 'signed24', 'u&0x800000U?16777216:0', 'false?16777216:0', 1),
    (header, 'signed Q15', 'u&0x8000U?65536:0', 'u&0x8000U?32768:0', 3),
    (header, 'consent', 'if (!consent) return Status::unauthorized;', '(void)consent;', 6),
    (header, 'stale producer', 'if (t!=token_) return Status::conflict;\n        return fence_.deliver', 'return fence_.deliver', 9),
    (header, 'gap', 'first!=next_ || ', '', 25),
    (header, 'hop length', 'words.size()!=contracts::audio_hop || ', '', 26),
    (header, 'clock', 'end<=last_end_ ||', 'false ||', 28),
    (header, 'full ring', 'if (next==tail_.load(std::memory_order_acquire))', 'if (false)', 20),
    (header, 'stale deadline equality', '>=max_age', '>max_age', 14),
    (header, 'purge without drain', ' || !fence_.drained()', '', 22),
    (header, 'purge without native proof', 'if (auto s=verify();s!=Status::ok) return s;', '(void)verify;', 23),
    (header, 'mute not latched', 'void mute() noexcept { fence_.close(); }', 'void mute() noexcept {}', 24),
    ('maintenance_interlock.hpp', 'minimum credits', 'if (minimum.bytes<required.get()->bytes || minimum.cycles<required.get()->cycles) return Status::resource_limit;\n        if (!authority_', 'if (false) return Status::resource_limit;\n        if (!authority_', 53),
    (header, 'release proof', 'if (auto s=native_.verify_audio_released(t);s!=Status::ok) return s;', '', 42),
    (header, 'revoke stop', 'ingress_.mute(); (void)control.request_audio_stop(t.runtime_epoch); return Status::conflict;', 'return Status::conflict;', 55),
]
selected=mutants[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else mutants
for relative, name, old, new, expected in selected:
    original = (app / relative).read_text()
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        for p in app.glob('*.hpp'):
            (tmp / p.name).write_bytes(p.read_bytes())
        (tmp / relative).write_text(original.replace(old, new, 1))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','audio_dsp','resources') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests/audio_ingress_test.cpp'), '-o', str(binary)], check=True)
        # The probe includes a 10,000-hop cross-thread handoff; preserve the
        # exact assertion oracle but bound scheduler contention under parallel CTest.
        result = subprocess.run([str(binary)], timeout=45)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
