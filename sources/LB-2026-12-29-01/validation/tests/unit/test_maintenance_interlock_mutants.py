"""Isolated weakened maintenance boundaries must fail at exact assertions."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
app = root / 'firmware/main'
resources = root / 'firmware/components/resources/include'
lease = 'luma/resources/exclusive_lease.hpp'
interlock = 'maintenance_interlock.hpp'
scheduler = 'runtime_scheduler.hpp'
mutants = [
    (resources, lease, 'claim after seal', 'if (executing_ || sealed_) return R::failure(Status::busy);', 'if (executing_) return R::failure(Status::busy);', 21),
    (resources, lease, 'use after seal', ' && !sealed_', '', 64),
    (resources, lease, 'bind after seal', 'if (sealed_ || !e', 'if (!e', 10),
    (resources, lease, 'held resource ignored', 'sealed_ && !held_ && !executing_', 'sealed_ && !executing_', 11),
    (resources, lease, 'bound absence rollback', 'if (!e || e->bound) return Status::conflict;', 'if (!e) return Status::conflict;', 12),
    (resources, lease, 'absence proof ignored', 'return release(h,static_cast<Verify&&>(verify));', '(void)verify; return release(h,[]() noexcept {return Status::ok;});', 17),
    (app, 'local_consent_authority.hpp', 'local proof ignored', 'if (!verifier_.verify_local_consent(proof,s))', 'if (false && !verifier_.verify_local_consent(proof,s))', 3),
    (app, interlock, 'audio before activation', '!activated_ || !healthy() || cutoff_requested_ || audio_bound_', '!healthy() || cutoff_requested_ || audio_bound_', 49),
    (app, interlock, 'stale stop token', 'if (!audio_bound_ || token!=audio_)', 'if (!audio_bound_ || (static_cast<void>(token),false))', 75),
    (app, interlock, 'one-shot restart', 'if (stopping_ || audio_.capture_epoch) return Status::conflict;', '', 73),
    (app, 'local_consent_authority.hpp', 'one-shot sticky revoke', '{ revoked_=true; return false; }', '{ return false; }', 69),
    (app, interlock, 'audio release proof ignored', 'native_.verify_audio_released(audio_)', 'Status::ok', 15),
    (app, interlock, 'worker idle before chunk', ' || native_.verify_worker_idle(epoch)!=Status::ok) return Status::conflict;', ') return Status::conflict;', 63),
    (app, interlock, 'worker idle after chunk', ' || native_.verify_worker_idle(epoch)!=Status::ok) { fault_=true;', ') { fault_=true;', 60),
    (app, interlock, 'retire without worker proof', 'if (auto s=native_.verify_worker_idle(epoch);s!=Status::ok) return s;', '', 22),
    (app, scheduler, 'composition generation', 'owner_.matches(port_,epoch_,port_.lease_generation())', 'true', 42),
    (app, scheduler, 'issuer identity', ' && safety_.matches(epoch_,port_)', '', 54),
    (app, scheduler, 'maintenance deadline', 'last_>=deadline_', 'last_>deadline_', 45),
]
selected=mutants[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else mutants
for directory, relative, name, old, new, expected in selected:
    original = (directory / relative).read_text()
    assert old in original, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        for p in app.glob('*.hpp'):
            (tmp / p.name).write_bytes(p.read_bytes())
        header = tmp / relative
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(original.replace(old, new))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-fsanitize=undefined', '-fno-sanitize-recover=all', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','render','resources') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests/maintenance_interlock_test.cpp'), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
