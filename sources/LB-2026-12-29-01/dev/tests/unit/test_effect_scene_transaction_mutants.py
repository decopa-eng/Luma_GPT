"""Exact-exit and stderr checks for versioned effect transactions."""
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
CASES = [
    (P, 'e.schema!=1 || ', '', T, 1),
    (P, 'e.id==EffectId::solid && e.end_color!=Rgb8{}', 'false', T, 2),
    (A, ' || old.patch.effect!=c.patch.effect', '', T, 10),
    (I, 'if (patch.effect) next.effect = *patch.effect;', '', T, 12),
    (I, ' || next.effect != state_.effect', '', T, 12),
    (L, '(!c.patch.effect || *c.patch.effect==live.effect)', 'true', U, 107),
    (C, 'if (auto r=prepare(s);r!=Status::ok) return reject(r);', '(void)prepare(s);', U, 100),
    (C, 'discard();return cancel(h,r);', 'return cancel(h,r);', U, 100),
    (C, 'if (!auth_.permits(p.command)) return reject(Status::unauthorized);', '', U, 103),
    (C, 'if constexpr (requires {publish(control::AppliedLightScene{},std::uint64_t{});})\n            publish(*scene_.last_committed(),committed_at);\n        else publish(*scene_.last_committed());\n        const auto old=scene_credit_;scene_credit_=h;\n        if (old && ledger_.release(*old)!=Status::ok) {quarantine_=old;fail_closed();return Status::driver_fault;}',
     'const auto old=scene_credit_;scene_credit_=h;\n        if (old && ledger_.release(*old)!=Status::ok) {quarantine_=old;fail_closed();return Status::driver_fault;}\n        if constexpr (requires {publish(control::AppliedLightScene{},std::uint64_t{});})\n            publish(*scene_.last_committed(),committed_at);\n        else publish(*scene_.last_committed());', U, 105),
    (E, 'domain::decode_srgb(selection.end_color)', 'domain::decode_srgb(primary)', T, 15),
    (R, 'g.active_effect=next;', 'static_cast<void>(next);', T, 15),
]
selected = CASES[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else CASES
for path, old, new, test, expected in selected:
    original = (ROOT/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-effect-transaction-mutant-') as tmp:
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
