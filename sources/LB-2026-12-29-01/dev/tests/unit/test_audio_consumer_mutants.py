"""Isolated weakened modulation, consent and final dispatch boundaries."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
compiler = sys.argv[2]
app = root / 'firmware/main'
render = root / 'firmware/components/render/include'
dsp = root / 'firmware/components/audio_dsp/include'
mod = 'luma/render/audio_modulation.hpp'
coord = 'luma/render/output_coordinator.hpp'
consumer = 'audio_consumer'
dispatch = 'audio_dispatch'
mutants = [
    (render, mod, consumer, 'gain range', 'config_.gain_q8<=1024', 'true', 17),
    (render, mod, consumer, 'stale equality', 'now-f.stamp.end_us>=age', 'now-f.stamp.end_us>age', 5),
    (render, mod, consumer, 'sample replay', 'f.stamp.first_sample<stamp_.first_sample', 'false', 10),
    (render, mod, consumer, 'spectral validity', '!s.valid ||', 'false ||', 13),
    (render, mod, consumer, 'release duration', 'rising?config_.attack_us:config_.release_us', 'config_.attack_us', 2),
    (render, mod, consumer, 'gain clamp', 'gained>32768?32768U:gained', 'gained', 45),
    (render, mod, consumer, 'inactive neutral', 'm.active && m.factor<=32768', 'm.factor<=32768', 7),
    (app, 'maintenance_interlock.hpp', consumer, 'lease generation', 'lease.sequence==audio_handle_.sequence &&', 'true &&', 27),
    (app, 'maintenance_interlock.hpp', consumer, 'wrong port identity', '&native_==&port &&', '(static_cast<void>(port),true) &&', 44),
    (app, 'audio_feature_consumer.hpp', consumer, 'scene identity', '*live==scene_ &&', 'true &&', 22),
    (app, 'audio_feature_consumer.hpp', consumer, 'post-render veto', 'if (!verify(*d.get(),live,armed,consent,now))', 'if (false)', 31),
    (app, 'audio_ingress.hpp', consumer, 'reader proof', 'return native_.verify_audio_readers_detached(t);', 'return Status::ok;', 43),
    (render, coord, dispatch, 'post-transform veto', 'if (!verify()) { discard_ready(); settle(now,Status::conflict); return R::failure(Status::conflict); }', 'if (false) { discard_ready(); settle(now,Status::conflict); return R::failure(Status::conflict); }', 17),
    (app, 'output_owner.hpp', dispatch, 'native start veto', 'if (!verify()) return driver_.start(t,c,false);', '(void)verify;', 22),
    (app, 'output_owner.hpp', dispatch, 'frame deadline', 'current<frame_deadline &&', '(static_cast<void>(frame_deadline),true) &&', 26),
    (app, 'runtime_scheduler.hpp', dispatch, 'consumer composition', 'if (!consumer.matches(safety_,epoch_)) return step(live);', '', 30),
    (app, 'runtime_scheduler.hpp', dispatch, 'withdrawal without frame', 'if (!consent) consumer.withdraw_consent();', '', 28),
    (app, 'runtime_scheduler.hpp', dispatch, 'protection during selection', 'protection_.load(std::memory_order_acquire)==0 && now>=last_', 'now>=last_', 33),
    (dsp, 'luma/audio_dsp/filter_candidate.hpp', consumer, 'wrong DC pole', '1069533518', '1069533517', 38),
    (dsp, 'luma/audio_dsp/filter_candidate.hpp', consumer, 'periodic window', '32768-cosine(i)+1', '32768-cosine(i+1)+1', 39),
]
selected=mutants[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else mutants
for base, relative, target, name, old, new, expected in selected:
    original = (base / relative).read_text()
    assert original.count(old) == 1, name
    with tempfile.TemporaryDirectory() as temp:
        tmp = pathlib.Path(temp)
        for p in app.glob('*.hpp'):
            (tmp / p.name).write_bytes(p.read_bytes())
        header = tmp / relative
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(original.replace(old, new, 1))
        binary = tmp / 'test'
        subprocess.run([compiler, '-std=c++20', '-Os', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wconversion', '-Wsign-conversion', '-Werror', '-pthread', '-I', str(tmp), '-I', str(app), *[arg for module in ('contracts','platform','audio_dsp','resources','render') for arg in ('-I',str(root / 'firmware/components' / module / 'include'))], str(app / 'tests' / (target+'_test.cpp')), '-o', str(binary)], check=True)
        result = subprocess.run([str(binary)], timeout=15, stdout=subprocess.DEVNULL)
        if result.returncode != expected:
            raise SystemExit(f'{name}: expected {expected}, got {result.returncode}')
        print(f'{name}: rejected at {expected}', flush=True)
