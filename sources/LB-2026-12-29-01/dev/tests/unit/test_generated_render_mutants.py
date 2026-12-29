"""Exact-exit and stderr checks for root-owned render/audio and generated TX slots."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(sys.argv[1]).resolve()
COMPILER = sys.argv[2]
APP = ROOT / 'firmware/main'
R = 'firmware/main/runtime_root.hpp'
C = 'firmware/components/render/include/luma/render/output_coordinator.hpp'
E = 'firmware/components/effects/include/luma/effects/basic_effects.hpp'
ROOT_TEST = 'firmware/main/tests/runtime_root_test.cpp'
GEN_TEST = 'tests/unit/generated_render_test.cpp'
CASES = [
    (R, 'const auto& effect=g.effects[g.active_effect];',
     'const auto effect=[&]() noexcept -> std::optional<effects::PreparedBasicEffect> { '
     ''
     'auto p=effects::PreparedBasicEffect::prepare_scene(c.intent().effect,static_cast<std::uint32_t>(Pixels),c.intent().color); '
     'return p.ok()?std::optional<effects::PreparedBasicEffect>{*p.get()}:std::nullopt; }();', ROOT_TEST, 100),
    (R, 'domain::scale(p,weight)', '(static_cast<void>(weight),p)', ROOT_TEST, 12),
    (R, 'return g.control->step_modulated(*g.consumer);', 'return g.control->step();', ROOT_TEST, 87),
    (R, 'g.cfg.modulation,g.cfg.audio_age_us);', 'g.cfg.modulation,g.cfg.audio_age_us+100000);', ROOT_TEST, 89),
    (R, ' || g.consumer_scene!=live', '', ROOT_TEST, 121),
    (R, 'g.capture=g.pending;', '', ROOT_TEST, 87),
    (C, ' || source!=*live', ' || (static_cast<void>(source),false)', GEN_TEST, 11),
    (C, '(void)G::blackout_codes(data_);\n        if (auto r=fill', 'if (auto r=fill', GEN_TEST, 16),
    (C, 'r!=Status::ok) {\n            (void)lease_.abort_fill(token);settle(now,Status::conflict);return r;', '(static_cast<void>(r),false)) {\n            (void)lease_.abort_fill(token);settle(now,Status::conflict);return r;', GEN_TEST, 12),
    (E, 'if (size!=mapping_.physical_count()) return Status::invalid;', 'if (false) return Status::invalid;', GEN_TEST, 4),
    (C, 'if (!pacer_.eligible(active_->ticket,now))', 'if (false)', GEN_TEST, 18),
]
selected = CASES[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else CASES
for path, old, new, test, expected in selected:
    original = (ROOT/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-generated-mutant-') as tmp:
        work = pathlib.Path(tmp)
        # Copy app headers so quoted includes cannot shadow the mutant.
        for p in APP.glob('*.hpp'):
            (work/p.name).write_bytes(p.read_bytes())
        header = work / (path.split('/include/',1)[1] if '/include/' in path else pathlib.Path(path).name)
        header.parent.mkdir(parents=True,exist_ok=True)
        header.write_text(original.replace(old,new,1))
        binary = work/'probe'
        cmd = [COMPILER,'-std=c++20','-Os','-fno-exceptions','-fno-rtti','-Wall','-Wextra','-Wconversion','-Wsign-conversion','-Werror',
               '-fsanitize=undefined','-fno-sanitize-recover=all','-pthread','-I',str(work),'-I',str(APP)]
        for module in ('contracts','resources','control','platform','render','audio_dsp','domain','effects','storage'):
            cmd.extend(['-I',str(ROOT/'firmware/components'/module/'include')])
        cmd.extend([str(ROOT/test),'-o',str(binary)])
        subprocess.run(cmd,check=True,timeout=40)
        result = subprocess.run([str(binary)],capture_output=True,text=True,timeout=15)
        if result.returncode!=expected or result.stderr.strip()!=f'assertion {expected}':
            raise AssertionError(f'{old}: expected {expected}, got {result.returncode}: {result.stderr}')
        print(f'{path}: {old!r} rejected at {expected}',flush=True)
