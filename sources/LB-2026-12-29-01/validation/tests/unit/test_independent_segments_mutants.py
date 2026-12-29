"""Exact-exit and stderr checks for independent segment styles and exact retained identity."""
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
K = 'firmware/components/contracts/include/luma/contracts/compact_light_patch.hpp'
W = 'tests/unit/independent_segments_test.cpp'
X = 'firmware/main/tests/compact_command_test.cpp'
CASES = [
    (P, 'if (e.layout.size!=2) return Status::invalid;', '', W, 1),
    (P, 'return validate_style(*e.second_style);', 'return Status::ok;', W, 4),
    (E, 'if (selection.second_style) return R::failure(contracts::Status::invalid);', '', W, 8),
    (E, 'second_input_?*second_input_:input_', 'input_', W, 11),
    (E, 'prepare_selection(local,*second.get(),style.primary)', 'prepare_selection(local,*second.get(),primary)', W, 11),
    (E, 'style.period_ms,style.seed,{},style.palette', 'style.period_ms,style.seed,{},{}', W, 14),
    (E, 'style.period_ms,style.seed,{},style.palette', 'style.period_ms,selection.seed,{},style.palette', W, 20),
    (E, 'style.period_ms,style.seed,{},style.palette', 'selection.period_ms,style.seed,{},style.palette', W, 16),
    (K, 'if (present_&16U) e.second_style=second_.expand();', '', X, 1),
    (K, 'second_=StoredStyle(*e.second_style);', 'second_=StoredStyle{};', X, 1),
    (P, 'constexpr bool operator==(const EffectSelection&) const noexcept = default;',
     'constexpr bool operator==(const EffectSelection& o) const noexcept {return id==o.id && schema==o.schema && end_color==o.end_color && period_ms==o.period_ms && seed==o.seed && layout==o.layout && palette==o.palette;}', T, 100),
]
selected = CASES[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else CASES
for path, old, new, test, expected in selected:
    original = (ROOT/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-independent-mutant-') as tmp:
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
        for module in ('contracts','resources','control','platform','render','audio_dsp','domain','effects'):
            cmd.extend(['-I',str(ROOT/'firmware/components'/module/'include')])
        cmd.extend([str(ROOT/test),'-o',str(binary)])
        subprocess.run(cmd,check=True,timeout=40)
        result = subprocess.run([str(binary)],capture_output=True,text=True,timeout=15)
        if result.returncode!=expected or result.stderr.strip()!=f'assertion {expected}':
            raise AssertionError(f'{old}: expected {expected}, got {result.returncode}: {result.stderr}')
        print(f'{path}: {old!r} rejected at {expected}',flush=True)
