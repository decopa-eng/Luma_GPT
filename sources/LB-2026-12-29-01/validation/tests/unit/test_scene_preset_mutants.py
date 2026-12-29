"""Exact failure probes for canonical preset decoding and common owner use."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(sys.argv[1]).resolve()
COMPILER = sys.argv[2]
APP = ROOT / 'firmware/main'
P = 'firmware/components/contracts/include/luma/contracts/scene_preset.hpp'
R = 'firmware/main/runtime_root.hpp'
T = 'tests/unit/scene_preset_test.cpp'
U = 'firmware/main/tests/effect_scene_transaction_test.cpp'
S = 'simulator/include/luma/simulator/virtual_storage.hpp'
V = 'tests/unit/preset_storage_test.cpp'
CASES = [
    (P, "b[0]='L';", "b[0]='X';", T, 2),
    (P, 'b.size()!=size || b[3]!=size', 'b.size()!=size', T, 8),
    (P, 'b.size()!=size || b[3]!=size', 'b.size()<size || b[3]!=size', T, 6),
    (P, 'if (!p.brightness) return Status::invalid;', '', T, 9),
    (P, 'if (b[68]>1) return R::failure(Status::invalid);', '', T, 30),
    (P, 'for(std::size_t i=69;i<v2_size;++i) if (b[i]!=0) return R::failure(Status::invalid);', '', T, 11),
    (P, 'if (flags>3) return R::failure(Status::invalid);', '', T, 12),
    (P, 'return validate_effect(p.effect,capacity);', 'static_cast<void>(capacity);return validate_effect(p.effect,UINT32_MAX);', T, 18),
    (P, 's.seed=get(b,o+7,4);', 's.seed=0;', T, 17),
    (P, 'return {{},brightness,color,effect};', 'return {PowerIntent::on,brightness,color,effect};', T, 17),
    (R, 'contracts::ScenePresetCodec::decode(bytes,std::numeric_limits<std::uint32_t>::max())', 'contracts::ScenePresetCodec::decode(bytes,static_cast<std::uint32_t>(Pixels))', U, 152),
    (S, 'medium[1 - previous.get()->slot]', 'medium[previous.get()->slot]', V, 6),
    (S, 'if (target != candidate || !Record::inspect(target, false).ok()) return Status::driver_fault;', '', V, 9),
    (S, 'if (!write(Record::marker_offset, Record::committed)) return Status::timeout;', 'target[Record::marker_offset]=Record::committed;', V, 6),
]
selected = CASES[int(sys.argv[3]):int(sys.argv[4])] if len(sys.argv)==5 else CASES
for path, old, new, test, expected in selected:
    original = (ROOT/path).read_text()
    if original.count(old)!=1:
        raise AssertionError(f'missing/ambiguous anchor: {old}')
    with tempfile.TemporaryDirectory(prefix='luma-preset-mutant-') as tmp:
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
        cmd.extend(['-I',str(ROOT/'simulator/include')])
        cmd.extend([str(ROOT/test),'-o',str(binary)])
        subprocess.run(cmd,check=True,timeout=40)
        result = subprocess.run([str(binary)],capture_output=True,text=True,timeout=15)
        if result.returncode!=expected or result.stderr.strip()!=f'assertion {expected}':
            raise AssertionError(f'{old}: expected {expected}, got {result.returncode}: {result.stderr}')
        print(f'{path}: {old!r} rejected at {expected}',flush=True)
