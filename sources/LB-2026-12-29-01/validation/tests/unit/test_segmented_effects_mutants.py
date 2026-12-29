"""Exact-exit and stderr checks for bounded segment/palette and committed scene validation."""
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
V = 'tests/unit/segmented_effects_test.cpp'
O = 'firmware/components/control/include/luma/control/light_intent_owner.hpp'
CASES = [
    (P, ' || r.start<end', ' || (static_cast<void>(end),false)', V, 7),
    (P, 'if (r!=SegmentRange{}) return Status::invalid;', 'if (false) return Status::invalid;', V, 4),
    (P, 'if (p.stops[i]!=PalettePoint{}) return Status::invalid;', 'if (false) return Status::invalid;', V, 13),
    (P, 'else if (i && p.stops[i].position<=p.stops[i-1].position)', 'else if (false)', V, 12),
    (P, 'if (e.palette.size && (e.id!=EffectId::gradient || e.end_color!=Rgb8{}))', 'if (false)', V, 14),
    (E, 'if (selection.palette.size) {', 'if (false) {', V, 20),
    (E, 'for (;cursor<start;++cursor) sink(cursor,domain::LinearRgb16{});', 'cursor=start;', V, 20),
    (E, 'if (second_) {if (auto s=emit(*second_,second_input_?*second_input_:input_);s!=Status::ok) return s;}', '', V, 20),
    (O, 'contracts::validate_light_patch(patch,capacity_)', 'contracts::validate_light_patch(patch)', T, 71),
    (P, 'constexpr bool operator==(const EffectSelection&) const noexcept = default;',
     'constexpr bool operator==(const EffectSelection& o) const noexcept {return id==o.id && schema==o.schema && end_color==o.end_color && period_ms==o.period_ms && seed==o.seed && palette==o.palette && second_style==o.second_style;}', T, 77),
    (P, 'constexpr bool operator==(const EffectSelection&) const noexcept = default;',
     'constexpr bool operator==(const EffectSelection& o) const noexcept {return id==o.id && schema==o.schema && end_color==o.end_color && period_ms==o.period_ms && seed==o.seed && layout==o.layout && second_style==o.second_style;}', T, 78),
    (E, 'if (!capacity_ || size!=capacity_) return Status::invalid;', 'if (!capacity_) return Status::invalid;', V, 18),
]
selected = CASES[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else CASES
for path, old, new, test, expected in selected:
    original = (ROOT/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-segment-mutant-') as tmp:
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
