"""Isolated storage and ownership faults; compile success and exact exits required."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(sys.argv[1]).resolve()
COMPILER = sys.argv[2]
APP = ROOT / 'firmware/main'
P = 'firmware/components/contracts/include/luma/contracts/compact_light_patch.hpp'
Q = 'firmware/main/owner_command_admission.hpp'
A = 'firmware/main/scoped_request_admission.hpp'
C = 'firmware/main/runtime_control.hpp'
T = 'firmware/main/tests/compact_command_test.cpp'
S = 'firmware/main/tests/scoped_transaction_test.cpp'
U = 'firmware/main/tests/runtime_control_test.cpp'
CASES = [
    (P, 'if (present_&1U) p.power=power_;', '', T, 1),
    (P, 'if (present_&2U) p.brightness=brightness_;', '', T, 1),
    (P, 'if (present_&4U) p.color=color_;', '', T, 1),
    (P, 'seed_=e.seed;', 'seed_=0;', T, 1),
    (P, 'starts_[i]=r.start;', 'starts_[i]=static_cast<std::uint16_t>(r.start);', T, 1),
    (P, 'groups_[i]=r.group;', 'groups_[i]=r.count;', T, 1),
    (P, 'if (r.mirror) mapping_|=static_cast<std::uint8_t>(2U<<(2U*i));', '', T, 1),
    (P, 'colors_[i]=e.palette.stops[i].color;', 'colors_[i]={};', T, 1),
    (Q, 'has_revision(c.revision.has_value())', 'has_revision(c.revision.value_or(0)!=0)', T, 5),
    (Q, 'command.epoch,entries_[head_].off_fence,command.revision', 'command.epoch,owner_.snapshot().stamp.off_fence,command.revision', S, 32),
    (Q, 'const auto command=entries_[head_].command.expand();', 'auto command=entries_[head_].command.expand();if(now>=command.expires_us) command.expires_us=now+1;', S, 81),
    (A, ' || old.patch.effect!=c.patch.effect', '', 'firmware/main/tests/effect_scene_transaction_test.cpp', 10),
    (P, 'seed(s.seed)', 'seed{}', T, 1),
    (P, 'period(s.period_ms)', 'period{}', T, 1),
    (P, 'primary(s.primary)', 'primary{}', T, 1),
    (P, 'end(s.end_color)', 'end{}', T, 1),
    (P, 'id(s.id)', 'id{}', T, 1),
    (P, 'schema(s.schema)', 'schema{}', T, 1),
    (P, 'stop_count(s.palette.size)', 'stop_count{}', T, 1),
    (P, 'positions[i]=s.palette.stops[i].position;', 'positions[i]=0;', T, 1),
    (P, 'colors[i]=s.palette.stops[i].color;', 'colors[i]={};', T, 1),
    (P, 'e.second_style=second_.expand();', 'e.second_style=SegmentStyle{};', T, 1),
    (Q, 'principal(c.peer.principal)', 'principal{}', T, 2),
    (Q, 'session(c.peer.session)', 'session{}', T, 2),
    (Q, 'transport(c.peer.transport)', 'transport{}', T, 2),
    (Q, 'operation(c.operation)', 'operation{}', T, 2),
]
selected = CASES[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else CASES
for path, old, new, test, expected in selected:
    original = (ROOT/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-compact-mutant-') as tmp:
        work = pathlib.Path(tmp)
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
