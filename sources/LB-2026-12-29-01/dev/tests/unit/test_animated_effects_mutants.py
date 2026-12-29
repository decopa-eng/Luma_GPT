"""Exact-exit and stderr checks for deterministic animated effects and scene time."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(sys.argv[1]).resolve()
COMPILER = sys.argv[2]
APP = ROOT / 'firmware/main'
P = 'firmware/components/contracts/include/luma/contracts/light_patch.hpp'
I = 'firmware/components/control/include/luma/control/light_intent_owner.hpp'
A = 'firmware/main/scoped_request_admission.hpp'
L = 'firmware/main/ledger_light_commit.hpp'
C = 'firmware/main/runtime_control.hpp'
E = 'firmware/components/effects/include/luma/effects/basic_effects.hpp'
R = 'firmware/main/runtime_root.hpp'
T = 'firmware/main/tests/effect_scene_transaction_test.cpp'
U = 'firmware/main/tests/runtime_control_test.cpp'
V = 'tests/unit/animated_effects_test.cpp'
CASES = [
    (P, 'e.period_ms<min_effect_period_ms || ', '', V, 1),
    (P, ' || e.period_ms>max_effect_period_ms', '', V, 1),
    (P, 'e.id==EffectId::noise ? e.seed>max_effect_seed : e.seed!=0', 'false', V, 3),
    (E, '(static_cast<std::uint32_t>(tick>>32)*0xc2b2ae35U)', '0U', V, 10),
    (E, 'auto x=seed ^', 'auto x=(static_cast<void>(seed),0U) ^', V, 10),
    (E, 'rem<period-rem?rem:period-rem', 'rem', V, 8),
    (E, '(std::uint64_t{rem}*65535U)/period', '(static_cast<void>(rem),0U)', V, 10),
    (R, 't.get()->start_us>=g.effect_origin_us?t.get()->start_us-g.effect_origin_us:0', 'backend_.now_us()>=g.effect_origin_us?backend_.now_us()-g.effect_origin_us:0', T, 44),
    (R, 'if (g.effect_key!=key) g.effect_origin_us=committed_at;', 'static_cast<void>(committed_at);', T, 45),
    (R, 'if (g.effect_key!=key) g.effect_origin_us=committed_at;', 'g.effect_origin_us=committed_at;', T, 47),
    (R, 'if (g.effect_key!=key) g.effect_origin_us=committed_at;', 'if (!g.effect_key) g.effect_origin_us=committed_at;', T, 54),
    (C, 'publish(*scene_.last_committed(),committed_at);', 'publish(*scene_.last_committed(),fresh);', U, 110),
]
selected = CASES[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else CASES
for path, old, new, test, expected in selected:
    original = (ROOT/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-animation-mutant-') as tmp:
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
