"""Exact-exit checks for mandatory stable capture capability and lifetime."""
import pathlib
import subprocess
import sys
import tempfile
import concurrent.futures
root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
app = root / 'firmware/main'
mutants = [
    ('maintenance_interlock.hpp', 'held release proof', 'if (stopping_ && verify_audio_stopped(epoch_)!=Status::ok)', 'if (false)', 22),
    ('maintenance_interlock.hpp', 'wrong stop token', 'if (!audio_bound_ || token!=audio_)', 'if (!audio_bound_ || (static_cast<void>(token),false))', 12),
    ('restartable_audio_port.hpp', 'reader detach proof', 'return native_.verify_audio_readers_detached(t);', 'return Status::ok;', 17),
    ('restartable_audio_port.hpp', 'retain old ingress', 'ingress_.reset(); released_=true;', 'released_=true;', 24),
    ('runtime_scheduler.hpp', 'resident storage', 'constexpr auto resident=Safety::resident_audio_bytes();', 'constexpr auto resident=std::size_t{0};', 1),
    ('runtime_scheduler.hpp', 'expired during start', 's==Status::ok && last_>=permit.grant().expires_us', 'false', 52),
    ('maintenance_interlock.hpp', 'start mute ignored', 'if (!native_.capture_healthy())', 'if (false)', 55),
    ('maintenance_interlock.hpp', 'restart minimum credits', 'if (minimum.bytes<required.get()->bytes || minimum.cycles<required.get()->cycles) return Status::resource_limit;\n        if (!authority_', 'if (false) return Status::resource_limit;\n        if (!authority_', 38),
    ('maintenance_interlock.hpp', 'cutoff veto', 'fault_ || cutoff_requested_ || token!=audio_', 'fault_ || token!=audio_', 58),
    ('local_consent_authority.hpp', 'sticky observed revoke', '{ revoked_=true; return false; }', '{ return false; }', 80),
    ('maintenance_interlock.hpp', 'live consumer authorization', 'consent_bound_ && authority_->active_authorized(token,audio_handle_)', 'consent_bound_', 72),
    ('runtime_scheduler.hpp', 'idle audio service', '                safety_.service_audio(last_);', '                // missing service', 11),
    ('local_consent_authority.hpp', 'post-start permission', ' || !verifier_.still_authorized(s)) {', ') {', 78),
]

def run(case):
    relative, name, old, new, expected = case
    original = (app / relative).read_text()
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        for p in app.glob('*.hpp'):
            (tmp / p.name).write_bytes(p.read_bytes())
        (tmp / relative).write_text(original.replace(old, new, 1))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fsanitize=undefined', '-fno-sanitize-recover=all', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','audio_dsp','resources','render') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests/audio_restart_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15, capture_output=True, text=True)
        if result.returncode != expected or result.stderr.strip() != f'assertion {expected}':
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}: {result.stderr}')
        return f'{name}: rejected at {expected}'

selected=mutants[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else mutants
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
    for message in pool.map(run, selected):
        print(message, flush=True)
